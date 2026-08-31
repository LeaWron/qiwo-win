#include "stdafx.h"
#include "QiwoWebDavSettings.h"

#include <WeaselUtility.h>
#include <wincrypt.h>
#include <cwctype>
#include <system_error>
#include <vector>

#pragma comment(lib, "crypt32.lib")

namespace {

const wchar_t kSection[] = L"webdav";
const wchar_t kDefaultRemotePath[] = L"qiwo-rime-sync";

std::wstring Trim(std::wstring value) {
  size_t first = 0;
  while (first < value.size() && iswspace(value[first])) {
    ++first;
  }

  size_t last = value.size();
  while (last > first && iswspace(value[last - 1])) {
    --last;
  }

  return value.substr(first, last - first);
}

std::wstring ReadIniString(const std::filesystem::path& file,
                           const wchar_t* key,
                           const wchar_t* default_value = L"") {
  std::wstring buffer(4096, L'\0');
  DWORD length =
      GetPrivateProfileStringW(kSection, key, default_value, buffer.data(),
                               static_cast<DWORD>(buffer.size()), file.c_str());
  buffer.resize(length);
  return buffer;
}

bool WriteIniString(const std::filesystem::path& file,
                    const wchar_t* key,
                    const std::wstring& value) {
  return WritePrivateProfileStringW(kSection, key, value.c_str(),
                                    file.c_str()) != FALSE;
}


// 密码用 DPAPI 加密后再落盘。此前是明文写进
// %APPDATA%\Rime\.qiwo-sync\webdav.ini —— 该目录虽然是当前用户私有，但同用户
// 的任何进程都能读，OneDrive 这类目录同步/备份工具也会把它整份带走。
// Configurator 早就注意到不能把密码放命令行（见那里的注释），传输是加固过的，
// 存储一直没有。
//
// CryptProtectData 的密钥绑定当前用户账户，所以另一个用户（或拷走这个文件的人）
// 解不开。密文经 base64 存进同一个 ini，键名换成 password_dpapi，好让旧版明文键
// 一眼可辨、迁移逻辑也不必猜。
const wchar_t kPasswordKey[] = L"password";
const wchar_t kProtectedPasswordKey[] = L"password_dpapi";

std::wstring ProtectPassword(const std::wstring& password) {
  if (password.empty()) {
    return {};
  }

  DATA_BLOB in{};
  in.pbData = reinterpret_cast<BYTE*>(const_cast<wchar_t*>(password.data()));
  in.cbData = static_cast<DWORD>(password.size() * sizeof(wchar_t));

  DATA_BLOB out{};
  if (!CryptProtectData(&in, L"Qiwo WebDAV password", nullptr, nullptr, nullptr,
                        CRYPTPROTECT_UI_FORBIDDEN, &out)) {
    return {};
  }

  DWORD chars = 0;
  std::wstring encoded;
  if (CryptBinaryToStringW(out.pbData, out.cbData,
                           CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, nullptr,
                           &chars) &&
      chars > 0) {
    encoded.resize(chars);
    if (CryptBinaryToStringW(out.pbData, out.cbData,
                             CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF,
                             encoded.data(), &chars)) {
      encoded.resize(wcslen(encoded.c_str()));
    } else {
      encoded.clear();
    }
  }

  SecureZeroMemory(out.pbData, out.cbData);
  LocalFree(out.pbData);
  return encoded;
}

std::wstring UnprotectPassword(const std::wstring& encoded) {
  if (encoded.empty()) {
    return {};
  }

  DWORD bytes = 0;
  if (!CryptStringToBinaryW(encoded.c_str(), 0, CRYPT_STRING_BASE64, nullptr,
                            &bytes, nullptr, nullptr) ||
      bytes == 0) {
    return {};
  }

  std::vector<BYTE> blob(bytes);
  if (!CryptStringToBinaryW(encoded.c_str(), 0, CRYPT_STRING_BASE64,
                            blob.data(), &bytes, nullptr, nullptr)) {
    return {};
  }

  DATA_BLOB in{};
  in.pbData = blob.data();
  in.cbData = bytes;

  DATA_BLOB out{};
  if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out)) {
    // 换了机器或换了用户账户就会走到这里。密码找不回来，让用户重填，
    // 而不是让同步反复用一个空密码去撞 401。
    return {};
  }

  std::wstring password(reinterpret_cast<const wchar_t*>(out.pbData),
                        out.cbData / sizeof(wchar_t));
  SecureZeroMemory(out.pbData, out.cbData);
  LocalFree(out.pbData);
  return password;
}

bool HasUrlScheme(const std::wstring& value) {
  return value.rfind(L"http://", 0) == 0 || value.rfind(L"https://", 0) == 0;
}

}  // namespace

std::filesystem::path QiwoWebDavSettingsFile() {
  return WeaselUserDataPath() / L".qiwo-sync" / L"webdav.ini";
}

QiwoWebDavSettings LoadQiwoWebDavSettings() {
  auto file = QiwoWebDavSettingsFile();
  QiwoWebDavSettings settings;
  settings.server_url = ReadIniString(file, L"server_url");
  settings.remote_path =
      ReadIniString(file, L"remote_path", kDefaultRemotePath);
  settings.username = ReadIniString(file, L"username");

  // 优先读 DPAPI 密文。读不出来（换了机器/换了用户账户）就当作没有密码，
  // 让用户重填，而不是拿空密码反复去撞 401。
  settings.password = UnprotectPassword(ReadIniString(file, kProtectedPasswordKey));
  auto legacy_password = ReadIniString(file, kPasswordKey);
  const bool needs_migration = !legacy_password.empty();
  if (settings.password.empty()) {
    settings.password = legacy_password;
  }

  settings.device_id = ReadIniString(file, L"device_id");
  settings.auto_sync = ReadIniString(file, L"auto_sync", L"0") == L"1";
  settings.sync_interval_minutes =
      _wtoi(ReadIniString(file, L"sync_interval_minutes", L"60").c_str());
  if (settings.sync_interval_minutes < 1)
    settings.sync_interval_minutes = 60;

  // 就地迁移。不这么做的话，只有用户下次主动打开设置对话框并点保存，明文才会
  // 消失——多数人不会，于是明文可能一直躺在那里。
  if (needs_migration) {
    SaveQiwoWebDavSettings(settings);
  }

  return settings;
}

bool SaveQiwoWebDavSettings(const QiwoWebDavSettings& settings) {
  auto file = QiwoWebDavSettingsFile();
  std::error_code error;
  std::filesystem::create_directories(file.parent_path(), error);
  if (error) {
    return false;
  }

  bool ok = true;
  ok &= WriteIniString(file, L"server_url", Trim(settings.server_url));
  ok &= WriteIniString(file, L"remote_path", Trim(settings.remote_path));
  ok &= WriteIniString(file, L"username", Trim(settings.username));
  // 密文写进 password_dpapi，同时把旧版的明文 password 键删掉（传 nullptr 即为
  // 删除）。DPAPI 失败时宁可不存密码也不回退明文——但要让调用方知道保存失败，
  // 否则用户会以为密码存上了。
  auto protected_password = ProtectPassword(settings.password);
  if (!settings.password.empty() && protected_password.empty()) {
    ok = false;
  }
  ok &= WriteIniString(file, kProtectedPasswordKey, protected_password);
  WritePrivateProfileStringW(kSection, kPasswordKey, nullptr, file.c_str());
  ok &= WriteIniString(file, L"device_id", Trim(settings.device_id));
  ok &= WriteIniString(file, L"auto_sync", settings.auto_sync ? L"1" : L"0");
  ok &= WriteIniString(file, L"sync_interval_minutes",
                       std::to_wstring(settings.sync_interval_minutes));
  WritePrivateProfileStringW(nullptr, nullptr, nullptr, file.c_str());
  return ok;
}

std::wstring BuildQiwoRemoteUrl(const QiwoWebDavSettings& settings) {
  auto server_url = Trim(settings.server_url);
  auto remote_path = Trim(settings.remote_path);

  if (server_url.empty()) {
    return {};
  }

  if (remote_path.empty()) {
    return server_url;
  }

  if (HasUrlScheme(remote_path)) {
    return remote_path;
  }

  while (!server_url.empty() &&
         (server_url.back() == L'/' || server_url.back() == L'\\')) {
    server_url.pop_back();
  }

  while (!remote_path.empty() &&
         (remote_path.front() == L'/' || remote_path.front() == L'\\')) {
    remote_path.erase(remote_path.begin());
  }

  if (remote_path.empty()) {
    return server_url;
  }

  return server_url + L"/" + remote_path;
}
