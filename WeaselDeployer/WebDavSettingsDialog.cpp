#include "stdafx.h"
#include "WebDavSettingsDialog.h"

#include <WeaselUtility.h>
#include <winhttp.h>
#include <memory>
#include <system_error>
#include <thread>
#include <vector>

namespace {
using InternetHandle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;

bool TestConnection(const std::wstring& url, const QiwoWebDavSettings& settings) {
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof(parts);
  parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength =
      parts.dwUserNameLength = parts.dwPasswordLength = static_cast<DWORD>(-1);
  if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) ||
      (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) ||
      !parts.dwHostNameLength || parts.dwUserNameLength || parts.dwPasswordLength)
    return false;

  InternetHandle session(WinHttpOpen(L"QiwoDeployer", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0), WinHttpCloseHandle);
  if (!session || !WinHttpSetTimeouts(session.get(), 10000, 10000, 10000, 10000))
    return false;

  std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
  InternetHandle connection(WinHttpConnect(session.get(), host.c_str(),
      parts.nPort, 0), WinHttpCloseHandle);
  if (!connection) return false;
  std::wstring path = L"/";
  if (parts.dwUrlPathLength) path.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
  if (parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
  InternetHandle request(WinHttpOpenRequest(connection.get(), L"PROPFIND",
      path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
      parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0),
      WinHttpCloseHandle);
  DWORD disabled = WINHTTP_DISABLE_REDIRECTS;
  if (!request || !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE,
                                    &disabled, sizeof(disabled))) return false;
  if ((!settings.username.empty() || !settings.password.empty()) &&
      !WinHttpSetCredentials(request.get(), WINHTTP_AUTH_TARGET_SERVER,
          WINHTTP_AUTH_SCHEME_BASIC, settings.username.c_str(),
          settings.password.c_str(), nullptr)) return false;

  if (!WinHttpSendRequest(request.get(), L"Depth: 0", static_cast<DWORD>(-1),
                          nullptr, 0, 0, 0) ||
      !WinHttpReceiveResponse(request.get(), nullptr)) return false;
  DWORD status = 0;
  DWORD size = sizeof(status);
  return WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE |
      WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size,
      WINHTTP_NO_HEADER_INDEX) && status >= 200 && status < 300;
}
}  // namespace

std::wstring WebDavSettingsDialog::GetText(int control_id) const {
  CWindow control = GetDlgItem(control_id);
  int length = control.GetWindowTextLength();
  std::vector<wchar_t> buffer(length + 1, L'\0');
  control.GetWindowText(buffer.data(), static_cast<int>(buffer.size()));
  return buffer.data();
}

void WebDavSettingsDialog::SetText(int control_id, const std::wstring& value) {
  SetDlgItemText(control_id, value.c_str());
}

LRESULT WebDavSettingsDialog::OnInitDialog(UINT, WPARAM, LPARAM, BOOL&) {
  settings_ = LoadQiwoWebDavSettings();

  SetText(IDC_WEBDAV_SERVER_URL, settings_.server_url);
  SetText(IDC_WEBDAV_REMOTE_PATH, settings_.remote_path);
  SetText(IDC_WEBDAV_USERNAME, settings_.username);
  SetText(IDC_WEBDAV_PASSWORD, settings_.password);
  SetText(IDC_WEBDAV_DEVICE_ID, settings_.device_id);

  CheckDlgButton(IDC_WEBDAV_AUTO_SYNC,
                 settings_.auto_sync ? BST_CHECKED : BST_UNCHECKED);
  SetDlgItemInt(IDC_WEBDAV_SYNC_INTERVAL, settings_.sync_interval_minutes,
                FALSE);

  CenterWindow();
  BringWindowToTop();
  return TRUE;
}

LRESULT WebDavSettingsDialog::OnClose(UINT, WPARAM, LPARAM, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT WebDavSettingsDialog::OnSave(WORD, WORD, HWND, BOOL&) {
  settings_.server_url = GetText(IDC_WEBDAV_SERVER_URL);
  settings_.remote_path = GetText(IDC_WEBDAV_REMOTE_PATH);
  settings_.username = GetText(IDC_WEBDAV_USERNAME);
  settings_.password = GetText(IDC_WEBDAV_PASSWORD);
  settings_.device_id = GetText(IDC_WEBDAV_DEVICE_ID);
  settings_.auto_sync = IsDlgButtonChecked(IDC_WEBDAV_AUTO_SYNC) == BST_CHECKED;
  settings_.sync_interval_minutes =
      GetDlgItemInt(IDC_WEBDAV_SYNC_INTERVAL, NULL, FALSE);
  if (settings_.sync_interval_minutes < 1)
    settings_.sync_interval_minutes = 60;

  if (BuildQiwoRemoteUrl(settings_).empty()) {
    ::MessageBoxW(m_hWnd, L"Please enter a WebDAV server URL.",
                  get_weasel_ime_name().c_str(), MB_ICONERROR | MB_OK);
    return 0;
  }

  if (!SaveQiwoWebDavSettings(settings_)) {
    ::MessageBoxW(m_hWnd, L"Failed to save WebDAV settings.",
                  get_weasel_ime_name().c_str(), MB_ICONERROR | MB_OK);
    return 0;
  }

  EndDialog(IDOK);
  return 0;
}

LRESULT WebDavSettingsDialog::OnCancel(WORD, WORD, HWND, BOOL&) {
  EndDialog(IDCANCEL);
  return 0;
}

LRESULT WebDavSettingsDialog::OnTestConnection(WORD, WORD, HWND, BOOL&) {
  if (test_id_) return 0;
  QiwoWebDavSettings temp;
  temp.server_url = GetText(IDC_WEBDAV_SERVER_URL);
  temp.remote_path = GetText(IDC_WEBDAV_REMOTE_PATH);
  temp.username = GetText(IDC_WEBDAV_USERNAME);
  temp.password = GetText(IDC_WEBDAV_PASSWORD);

  std::wstring url = BuildQiwoRemoteUrl(temp);
  if (url.empty()) {
    ::MessageBoxW(m_hWnd, L"Please enter a WebDAV server URL.",
                  get_weasel_ime_name().c_str(), MB_ICONERROR | MB_OK);
    return 0;
  }

  // Match completions even if the dialog closes and Windows reuses its HWND.
  static UINT_PTR next_test_id = 0;
  test_id_ = ++next_test_id;
  ::EnableWindow(GetDlgItem(IDC_WEBDAV_TEST_CONNECTION), FALSE);
  try {
    std::thread([window = m_hWnd, id = test_id_, url, temp] {
      bool ok = false;
      try {
        ok = TestConnection(url, temp);
      } catch (const std::exception&) {
        ok = false;
      }
      ::PostMessageW(window, kTestComplete, id, ok);
    }).detach();
  } catch (const std::system_error&) {
    PostMessage(kTestComplete, test_id_, FALSE);
  }
  return 0;
}

LRESULT WebDavSettingsDialog::OnTestComplete(UINT, WPARAM id, LPARAM ok, BOOL&) {
  if (!test_id_ || id != test_id_) return 0;
  test_id_ = 0;
  ::EnableWindow(GetDlgItem(IDC_WEBDAV_TEST_CONNECTION), TRUE);
  ::MessageBoxW(m_hWnd, ok ? L"Connection successful." : L"Connection failed.",
                get_weasel_ime_name().c_str(),
                MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
  return 0;
}
