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

  return 0;
}
