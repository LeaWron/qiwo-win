#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

std::filesystem::path FindRepoRoot() {
  auto current = std::filesystem::current_path();
  while (!current.empty()) {
    if (std::filesystem::exists(current / "RimeWithWeasel" /
                                "RimeWithWeasel.cpp") &&
        std::filesystem::exists(current / "WeaselTSF" / "EditSession.cpp")) {
      return current;
    }
    const auto parent = current.parent_path();
    if (parent == current) {
      break;
    }
    current = parent;
  }
  throw std::runtime_error("could not find qiwo-weasel root");
}

std::string ReadFile(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    throw std::runtime_error("could not open " + path.string());
  }
  return std::string(std::istreambuf_iterator<char>(stream),
                     std::istreambuf_iterator<char>());
}

void RequireContains(const std::string& haystack,
                     const std::string& needle,
                     const std::string& label) {
  if (haystack.find(needle) == std::string::npos) {
    throw std::runtime_error(label + " missing: " + needle);
  }
}

void RequireNotContains(const std::string& haystack,
                        const std::string& needle,
                        const std::string& label) {
  if (haystack.find(needle) != std::string::npos) {
    throw std::runtime_error(label + " should not contain: " + needle);
  }
}


// build.bat 用一份写死的 `call :stage_frost_subdir <name>` 列表来搬运数据仓的
// 子目录，而 qiwo-ibus / qiwo-mac / qiwo-android 都是整目录拷贝。也就是说数据仓
// 以后新增一个词典目录时，只有 Windows 会静默少发一部分数据——构建成功、安装
// 成功、方案加载时才发现词典不在。
//
// 这里把那份白名单和子模块里实际的目录对一遍。opencc 由 :build_opencc_data
// 单独处理（要先叠加 librime 自带的那份），tools/ 与 .github/ 是数据仓自己的
// 校验脚本和 CI，都不该进分发。
void RequireStagedSubdirsCoverTheDataRepo(const std::filesystem::path& root,
                                          const std::string& build_bat,
                                          const std::string& install_nsi) {
  const auto data_dir = root / "qiwo-rime-data";
  if (!std::filesystem::exists(data_dir / "rime_frost.schema.yaml")) {
    // 子模块未初始化（本机克隆常态）。CI 用 submodules: true，那里会真正校验。
    std::cout << "note: qiwo-rime-data submodule not initialized; "
                 "skipping staged-subdir coverage check\n";
    return;
  }

  const std::string handled_elsewhere[] = {"opencc"};
  const std::string not_distributed[] = {"tools", ".github", ".git"};

  for (const auto& entry : std::filesystem::directory_iterator(data_dir)) {
    if (!entry.is_directory()) {
      continue;
    }
    const auto name = entry.path().filename().string();
    bool skip = false;
    for (const auto& n : handled_elsewhere) {
      if (name == n) skip = true;
    }
    for (const auto& n : not_distributed) {
      if (name == n) skip = true;
    }
    if (skip) {
      continue;
    }
    RequireContains(build_bat, "call :stage_frost_subdir " + name,
                    "build.bat does not stage bundled data directory '" + name +
                        "'; the other three platforms copy the whole tree, so "
                        "only Windows would ship an incomplete data set");
    // 同一份白名单在 Windows 上有两处：build.bat 负责暂存到 output\data，
    // install.nsi 负责把它打进安装包。漏了后者的话数据在构建产物里有、在用户
    // 装到的东西里没有。
    RequireContains(install_nsi, "SetOutPath $INSTDIR" + std::string(1, 92) +
                                     "data" + std::string(1, 92) + name,
                    "install.nsi does not package bundled data directory '" +
                        name + "'");
  }
}

}  // namespace

int main() {
  const auto root = FindRepoRoot();
  const auto rime_with_weasel =
      ReadFile(root / "RimeWithWeasel" / "RimeWithWeasel.cpp");
  const auto build_bat = ReadFile(root / "build.bat");
  const auto build_qiwo_ps1 =
      ReadFile(root / "tools" / "build-qiwo.ps1");
  const auto gitmodules = ReadFile(root / ".gitmodules");

  RequireContains(rime_with_weasel, "kAutoCommitSpacingOption",
                  "Shared Rime option name");
  RequireContains(rime_with_weasel, "\"auto_commit_spacing\"",
                  "Rime option literal");
  RequireContains(rime_with_weasel, "\"var/option/auto_commit_spacing\"",
                  "Saved switcher option path");
  RequireContains(rime_with_weasel, "\"input/auto_commit_spacing\"",
                  "Legacy config fallback path");
  RequireContains(rime_with_weasel, "user_config_open",
                  "user.yaml should be opened through Rime user_config_open");
  RequireContains(rime_with_weasel, "_GetInitialAutoCommitSpacing",
                  "Initial option resolver");
  // Auto spacing is opt-in and remembered per device, so a machine with no
  // saved choice must start with it off.
  RequireContains(rime_with_weasel, "bool enabled = false;",
                  "Auto spacing defaults to off");
  RequireNotContains(rime_with_weasel, "bool enabled = true;",
                     "Auto spacing must not default to on");
  RequireContains(rime_with_weasel, "_GetLiveAutoCommitSpacing",
                  "Live option resolver");
  RequireContains(rime_with_weasel,
                  "rime_api->set_option(session_id, kAutoCommitSpacingOption",
                  "Session option seed");
  RequireContains(rime_with_weasel,
                  "rime_api->get_option(session_id, kAutoCommitSpacingOption)",
                  "Live session option read");
  RequireContains(rime_with_weasel,
                  "std::to_wstring((int)_GetLiveAutoCommitSpacing(session_id))",
                  "Config response uses live option");
  RequireNotContains(rime_with_weasel,
                     "std::to_wstring((int)_GetAutoCommitSpacing())",
                     "Static config response");

  const auto edit_session = ReadFile(root / "WeaselTSF" / "EditSession.cpp");
  RequireContains(edit_session, "config.auto_commit_spacing",
                  "TSF keeps config transport");
  RequireContains(edit_session, "GetTextBeforeComposition",
                  "TSF passes before-cursor context to formatter");
  RequireContains(edit_session, "GetTextAfterComposition",
                  "TSF passes after-cursor context to formatter");
  // The switcher hotkey and the auto_commit_spacing switch now ship in the
  // bundled data instead of being spliced into the user's default.custom.yaml.
  // Splicing destroyed hand-edited configs: `patch: # comment` did not match the
  // anchor, so a second top-level `patch:` key was appended and yaml-cpp kept
  // only the last one, discarding the user's schema_list.
  const auto deployer_configurator =
      ReadFile(root / "WeaselDeployer" / "Configurator.cpp");
  RequireNotContains(deployer_configurator, "AppendYamlPatchEntries",
                     "Deployer must not splice YAML into user config");
  RequireNotContains(deployer_configurator, "EnsureDefaultCustomYaml",
                     "Deployer must not rewrite default.custom.yaml");
  RequireNotContains(deployer_configurator, "switcher/hotkeys/@next",
                     "Switcher hotkey belongs to the bundled data");
  RequireNotContains(deployer_configurator, "switcher/save_options/@next",
                     "Save option belongs to the bundled data");

  // ... and the bundled data is what must carry them.
  const auto frost_default =
      ReadFile(root / "qiwo-rime-data" / "default.yaml");
  RequireContains(frost_default, "- F4",
                  "Bundled default.yaml adds the F4 switcher hotkey");
  RequireContains(frost_default, "- auto_commit_spacing",
                  "Bundled default.yaml persists the auto spacing option");
  const auto frost_schema =
      ReadFile(root / "qiwo-rime-data" / "rime_frost.schema.yaml");
  RequireContains(frost_schema, "- name: auto_commit_spacing",
                  "Bundled schema declares the auto spacing switch");

  RequireContains(gitmodules, "path = qiwo-rime-data",
                  "qiwo-rime-data submodule path");
  RequireContains(gitmodules, "LeaWron/qiwo-rime-data.git",
                  "qiwo-rime-data submodule URL");
  RequireNotContains(gitmodules, "gaboolic/rime-frost.git",
                     "upstream rime-frost is consumed through qiwo-rime-data");
  RequireContains(build_bat,
                  R"(set QIWO_FROST_ROOT=%WEASEL_ROOT%\qiwo-rime-data)",
                  "Default batch data root");
  RequireContains(build_bat, "submodule update --init qiwo-rime-data",
                  "Batch initializes the data submodule");
  RequireContains(build_qiwo_ps1,
                  R"($WeaselRoot "qiwo-rime-data")",
                  "PowerShell data root");
  RequireContains(build_qiwo_ps1, "submodule update --init qiwo-rime-data",
                  "PowerShell initializes the data submodule");
  RequireNotContains(build_bat, "qiwo-ibusr\\rime-frost",
                     "Batch data root must not depend on Linux repository");
  RequireNotContains(build_qiwo_ps1, "qiwo-ibusr/rime-frost",
                     "PowerShell data root must not depend on Linux repository");

  // The bundled data is staged flat into the shared data directory; nesting it
  // one level deeper is what forced init-frost to copy 153MB into %APPDATA%.
  RequireContains(build_bat, ":stage_frost_shared_data",
                  "Batch stages the bundled data flat");
  RequireNotContains(build_bat, "call :stage_qiwo_frost",
                     "The nested rime-frost staging step is gone");

  const auto install_nsi = ReadFile(root / "output" / "install.nsi");
  RequireStagedSubdirsCoverTheDataRepo(root, build_bat, install_nsi);

  // WebDAV 密码不得明文落盘。此前是直接写进
  // %APPDATA%\Rime\.qiwo-sync\webdav.ini —— 该目录是当前用户私有，但同用户的
  // 任何进程都能读，OneDrive 这类目录同步工具也会把它整份带走。
  // Configurator 早就注意到不能把密码放命令行（改用环境变量传给子进程），
  // 传输一直是加固的，存储不是。
  const auto webdav_settings =
      ReadFile(root / "WeaselDeployer" / "QiwoWebDavSettings.cpp");
  RequireContains(webdav_settings, "CryptProtectData",
                  "Password must be encrypted with DPAPI before it hits disk");
  RequireContains(webdav_settings, "CryptUnprotectData",
                  "Password must be decrypted through DPAPI");
  RequireContains(webdav_settings, "kProtectedPasswordKey",
                  "Encrypted password needs its own ini key");
  // 断在形状上而不是某个字面量：settings.password 只该作为 ProtectPassword() 的
  // 唯一实参出现。一旦它成为某个调用的非首个参数（WriteIniString(file, KEY,
  // settings.password) 就是这个形状），说明明文又被写出去了。
  // 先前只断言字面量 L"password"，把常量名换成 kPasswordKey 就能绕过去。
  RequireNotContains(webdav_settings, ", settings.password)",
                     "The plaintext password must never be written out");
  RequireContains(webdav_settings, "ProtectPassword(settings.password)",
                  "The password must go through DPAPI before being stored");
  // 旧版留下的明文键必须被主动删掉，而不是只停止写入
  RequireContains(webdav_settings,
                  "WritePrivateProfileStringW(kSection, kPasswordKey, nullptr",
                  "Legacy plaintext key must be removed from the ini");
  RequireContains(webdav_settings, "SaveQiwoWebDavSettings(settings);",
                  "Loading a legacy plaintext password must migrate it in place");

  // GPL-3 §4/§5(a)：内置数据的许可证与改动声明必须随安装包分发。
  // build.bat 把 LICENSE 拷成 LICENSE.rime-data.txt、QIWO-CHANGES.md 原样拷，
  // install.nsi 靠 data\*.txt 与 data\*.md 兜住它们。
  RequireContains(build_bat, "LICENSE.rime-data.txt",
                  "Batch stages the bundled data license");
  RequireContains(build_bat, "QIWO-CHANGES.md",
                  "Batch stages the statement of modifications");
  RequireContains(install_nsi, R"(File /nonfatal "data\*.txt")",
                  "Installer packages the bundled data license");
  RequireContains(install_nsi, R"(File /nonfatal "data\*.md")",
                  "Installer packages the statement of modifications");

  return 0;
}
