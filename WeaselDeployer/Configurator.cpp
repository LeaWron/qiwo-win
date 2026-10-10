#include "stdafx.h"
#include "WeaselDeployer.h"
#include "Configurator.h"
#include "SwitcherSettingsDialog.h"
#include "UIStyleSettings.h"
#include "UIStyleSettingsDialog.h"
#include "DictManagementDialog.h"
#include "QiwoWebDavSettings.h"
#include "QiwoInstallationHelper.h"
#include "WebDavSettingsDialog.h"
#include <WeaselConstants.h>
#include <WeaselIPC.h>
#include <WeaselIPCData.h>
#include <WeaselUtility.h>
#pragma warning(disable : 4005)
#include <rime_api.h>
#include <rime_levers_api.h>
#pragma warning(default : 4005)
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>
#include "WeaselDeployer.h"

namespace {

static std::filesystem::path InstallDir() {
  WCHAR exe_path[MAX_PATH] = {0};
  GetModuleFileNameW(GetModuleHandle(NULL), exe_path, _countof(exe_path));
  return std::filesystem::path(exe_path).remove_filename();
}

static std::filesystem::path QiwoSyncToolPath() {
  auto dir = InstallDir();
  auto bundled = dir / L"qiwo-sync" / L"qiwo-rime-sync.exe";
  if (std::filesystem::exists(bundled)) {
    return bundled;
  }
  return dir / L"qiwo-rime-sync.exe";
}

static std::wstring GetEnvVar(const wchar_t* name) {
  DWORD len = GetEnvironmentVariableW(name, nullptr, 0);
  if (len == 0) {
    return {};
  }

  std::wstring value(len, L'\0');
  DWORD written = GetEnvironmentVariableW(name, value.data(), len);
  if (written == 0) {
    return {};
  }

  value.resize(written);
  return value;
}

static std::wstring Hostname() {
  WCHAR buffer[MAX_COMPUTERNAME_LENGTH + 1] = {0};
  DWORD size = _countof(buffer);
  if (GetComputerNameW(buffer, &size) && size > 0) {
    return std::wstring(buffer, size);
  }
  return L"unknown";
}

static std::wstring ResolveQiwoDeviceId(
    const std::wstring& configured_device_id = std::wstring()) {
  auto device_id = GetEnvVar(L"QIWO_DEVICE_ID");
  if (device_id.empty()) {
    device_id = configured_device_id;
  }
  if (device_id.empty()) {
    device_id = Hostname();
  }
  return device_id;
}

static std::wstring QuoteArg(const std::wstring& value) {
  if (value.empty()) {
    return L"\"\"";
  }

  std::wstring quoted = L"\"";
  size_t backslashes = 0;
  for (wchar_t ch : value) {
    if (ch == L'\\') {
      ++backslashes;
    } else if (ch == L'"') {
      quoted.append(backslashes * 2 + 1, L'\\');
      quoted += ch;
      backslashes = 0;
    } else {
      quoted.append(backslashes, L'\\');
      backslashes = 0;
      quoted += ch;
    }
  }
  quoted.append(backslashes * 2, L'\\');
  quoted += L"\"";
  return quoted;
}

struct ProcessResult {
  int exit_code = 1;
  std::wstring output;
};

static std::wstring ProcessOutputToWide(const std::string& output) {
  if (output.empty()) {
    return {};
  }
  auto wide = string_to_wstring(output, CP_UTF8);
  if (wide.empty()) {
    wide = string_to_wstring(output);
  }
  return wide;
}

static ProcessResult RunProcess(const std::filesystem::path& exe,
                                const std::wstring& args,
                                const std::filesystem::path& cancel_file = {}) {
  std::wstring command_line = QuoteArg(exe.wstring());
  if (!args.empty()) {
    command_line += L" ";
    command_line += args;
  }

  SECURITY_ATTRIBUTES sa = {0};
  sa.nLength = sizeof(sa);
  sa.bInheritHandle = TRUE;
  sa.lpSecurityDescriptor = nullptr;

  HANDLE read_pipe = nullptr;
  HANDLE write_pipe = nullptr;
  if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) {
    return {(int)GetLastError(), L""};
  }
  SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

  STARTUPINFOW si = {0};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
  si.wShowWindow = SW_HIDE;
  si.hStdOutput = write_pipe;
  si.hStdError = write_pipe;
  si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

  PROCESS_INFORMATION pi = {0};
  std::vector<wchar_t> buffer(command_line.begin(), command_line.end());
  buffer.push_back(L'\0');

  BOOL ok = CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, TRUE,
                           CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
  CloseHandle(write_pipe);
  if (!ok) {
    auto error = GetLastError();
    CloseHandle(read_pipe);
    return {(int)error, L""};
  }

  std::string output;
  char chunk[4096];
  for (;;) {
    DWORD available = 0;
    while (PeekNamedPipe(read_pipe, nullptr, 0, nullptr, &available, nullptr) &&
           available > 0) {
      DWORD bytes_read = 0;
      if (!ReadFile(read_pipe, chunk, sizeof(chunk), &bytes_read, nullptr) ||
          bytes_read == 0) {
        break;
      }
      output.append(chunk, chunk + bytes_read);
      available = 0;
    }

    if (!cancel_file.empty() && std::filesystem::exists(cancel_file)) {
      // Only the network subprocess is interruptible. Its durable local change
      // journal survives termination; native dictionary writes are never killed.
      TerminateProcess(pi.hProcess, 4);
    }
    if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) {
      break;
    }
  }

  DWORD bytes_read = 0;
  while (ReadFile(read_pipe, chunk, sizeof(chunk), &bytes_read, nullptr) &&
         bytes_read > 0) {
    output.append(chunk, chunk + bytes_read);
  }

  DWORD exit_code = 1;
  GetExitCodeProcess(pi.hProcess, &exit_code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  CloseHandle(read_pipe);
  return {(int)exit_code, ProcessOutputToWide(output)};
}

static std::wstring BuildSyncFailureMessage(const ProcessResult& result) {
  std::wstring message = L"Qiwo WebDAV sync failed.\n\nExit code: ";
  message += std::to_wstring(result.exit_code);
  if (!result.output.empty()) {
    message += L"\n\n";
    auto output = result.output;
    if (output.size() > 1800) {
      output = output.substr(0, 1800);
      output += L"\n...";
    }
    message += output;
  }
  return message;
}

static std::wstring CommonQiwoArgs(
    const std::wstring& configured_device_id = std::wstring()) {
  std::wstring args = L"--frontend weasel --rime-user-dir ";
  args += QuoteArg(WeaselUserDataPath().wstring());

  args += L" --device-id ";
  args += QuoteArg(ResolveQiwoDeviceId(configured_device_id));

  return args;
}


static void CreateFileIfNotExist(std::string filename) {
  std::filesystem::path file_path = WeaselUserDataPath() / u8tow(filename);
  DWORD dwAttrib = GetFileAttributes(file_path.c_str());
  if (!(INVALID_FILE_ATTRIBUTES != dwAttrib &&
        0 == (dwAttrib & FILE_ATTRIBUTE_DIRECTORY))) {
    std::wofstream o(file_path.c_str(), std::ios::app);
    o.close();
  }
}

}  // namespace

Configurator::Configurator() {
  // Qiwo's switcher hotkey and the auto_commit_spacing switch now ship in the
  // bundled data (qiwo-rime-data's default.yaml and schema files) instead of
  // being spliced into the user's default.custom.yaml. Splicing destroyed
  // hand-edited configs: `patch: # comment` did not match the anchor, so a
  // second top-level `patch:` key was appended and yaml-cpp kept only the last
  // one, silently discarding the user's schema_list.
  CreateFileIfNotExist("weasel.custom.yaml");
}

void Configurator::Initialize() {
  RIME_STRUCT(RimeTraits, weasel_traits);
  std::string shared_dir = wtou8(WeaselSharedDataPath().wstring());
  std::string user_dir = wtou8(WeaselUserDataPath().wstring());
  weasel_traits.shared_data_dir = shared_dir.c_str();
  weasel_traits.user_data_dir = user_dir.c_str();
  weasel_traits.prebuilt_data_dir = weasel_traits.shared_data_dir;
  std::string distribution_name = wtou8(get_weasel_ime_name());
  weasel_traits.distribution_name = distribution_name.c_str();
  weasel_traits.distribution_code_name = WEASEL_CODE_NAME;
  weasel_traits.distribution_version = WEASEL_VERSION;
  weasel_traits.app_name = "rime.weasel";
  std::string log_dir = WeaselLogPath().u8string();
  weasel_traits.log_dir = log_dir.c_str();
  RimeApi* rime_api = rime_get_api();
  assert(rime_api);
  rime_api->setup(&weasel_traits);
  LOG(INFO) << "WeaselDeployer reporting.";
  rime_api->deployer_initialize(NULL);
}

static bool configure_switcher(RimeLeversApi* api,
                               RimeSwitcherSettings* switchcer_settings,
                               bool* reconfigured) {
  RimeCustomSettings* settings = (RimeCustomSettings*)switchcer_settings;
  if (!api->load_settings(settings))
    return false;
  SwitcherSettingsDialog dialog(switchcer_settings);
  if (dialog.DoModal() == IDOK) {
    if (api->save_settings(settings))
      *reconfigured = true;
    return true;
  }
  return false;
}

static bool configure_ui(RimeLeversApi* api,
                         UIStyleSettings* ui_style_settings,
                         bool* reconfigured) {
  RimeCustomSettings* settings = ui_style_settings->settings();
  if (!api->load_settings(settings))
    return false;
  UIStyleSettingsDialog dialog(ui_style_settings);
  if (dialog.DoModal() == IDOK) {
    if (api->save_settings(settings))
      *reconfigured = true;
    return true;
  }
  return false;
}

int Configurator::Run(bool installing) {
  if (installing) {
    InitFrost();
  }

  RimeModule* levers = rime_get_api()->find_module("levers");
  if (!levers)
    return 1;
  RimeLeversApi* api = (RimeLeversApi*)levers->get_api();
  if (!api)
    return 1;

  bool reconfigured = false;

  RimeSwitcherSettings* switcher_settings = api->switcher_settings_init();
  UIStyleSettings ui_style_settings;

  bool skip_switcher_settings =
      installing && !api->is_first_run((RimeCustomSettings*)switcher_settings);
  bool skip_ui_style_settings =
      installing && !api->is_first_run(ui_style_settings.settings());

  (skip_switcher_settings ||
   configure_switcher(api, switcher_settings, &reconfigured)) &&
      (skip_ui_style_settings ||
       configure_ui(api, &ui_style_settings, &reconfigured));

  api->custom_settings_destroy((RimeCustomSettings*)switcher_settings);

  if (installing || reconfigured) {
    return UpdateWorkspace(reconfigured);
  }
  return 0;
}

namespace {
static std::wstring StateArgs(const std::wstring& command);
static std::wstring BeginNative(const wchar_t* phase);
static bool NativePhase(const std::wstring& id, const wchar_t* phase);
static std::wstring BeginApply(const wchar_t* kind);
static bool CompleteApply(const std::wstring& id, bool ok, bool cancelled = false);
}

int Configurator::UpdateWorkspace(bool report_errors) {
  HANDLE hMutex = CreateMutex(NULL, TRUE, L"QiwoDeployerMutex");
  if (!hMutex) {
    LOG(ERROR) << "Error creating QiwoDeployerMutex.";
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    LOG(WARNING) << "another deployer process is running; aborting operation.";
    CloseHandle(hMutex);
    if (report_errors) {
      // MessageBox(NULL,
      // L"正在執行另一項部署任務，方纔所做的修改將在輸入法再次啓動後生效。",
      // L"【小狼毫】", MB_OK | MB_ICONINFORMATION);
      MSG_BY_IDS(IDS_STR_DEPLOYING_RESTARTREQ, IDS_STR_WEASEL,
                 MB_OK | MB_ICONINFORMATION);
    }
    return 1;
  }

  auto native_id = BeginNative(L"waiting-deploy");
  if (native_id.empty()) { CloseHandle(hMutex); return 1; }
  const auto cancel_file = WeaselUserDataPath() / L".qiwo-sync" / L"native-cancel" / native_id;
  weasel::Client client;
  if (client.Connect()) {
    if (client.SyncControl(0) != 0x51535731) { NativePhase(native_id, L"failed"); CloseHandle(hMutex); return 1; }
    while (client.SyncControl(4) != 1) {
      if (std::filesystem::exists(cancel_file)) { NativePhase(native_id, L"cancelled"); CloseHandle(hMutex); return 4; }
      Sleep(200);
      if (!client.Connect()) { NativePhase(native_id, L"failed"); CloseHandle(hMutex); return 1; }
    }
  }

  NativePhase(native_id, L"deploying");
  int result = 0;
  {
    RimeApi* rime = rime_get_api();
    auto task = BeginApply(L"deploy");
    const bool deployed = rime->deploy() != 0;
    const bool configured = rime->deploy_config_file("weasel.yaml", "config_version") != 0;
    rime->join_maintenance_thread();
    const bool ok = deployed && configured;
    if (task.empty() || !CompleteApply(task, ok) || !ok) result = 1;
  }

  if (client.Connect() && client.SyncControl(6) != 1) result = 1;
  NativePhase(native_id, result == 0 ? L"succeeded" : L"failed");
  CloseHandle(hMutex); // exclusion covers deployment and service recovery
  return result;
}

int Configurator::DictManagement() {
  HANDLE hMutex = CreateMutex(NULL, TRUE, L"QiwoDeployerMutex");
  if (!hMutex) {
    LOG(ERROR) << "Error creating QiwoDeployerMutex.";
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    LOG(WARNING) << "another deployer process is running; aborting operation.";
    CloseHandle(hMutex);
    // MessageBox(NULL, L"正在執行另一項部署任務，請稍候再試。", L"【小狼毫】",
    // MB_OK | MB_ICONINFORMATION);
    MSG_BY_IDS(IDS_STR_DEPLOYING_WAIT, IDS_STR_WEASEL,
               MB_OK | MB_ICONINFORMATION);
    return 1;
  }

  weasel::Client client;
  if (client.Connect()) {
    LOG(INFO) << "Turning WeaselServer into maintenance mode.";
    client.StartMaintenance();
  }

  {
    RimeApi* rime = rime_get_api();
    if (RIME_API_AVAILABLE(rime, run_task)) {
      rime->run_task("installation_update");  // setup user data sync dir
    }
    DictManagementDialog dlg;
    dlg.DoModal();
  }

  CloseHandle(hMutex);  // should be closed before resuming service.

  if (client.Connect()) {
    LOG(INFO) << "Resuming service.";
    client.EndMaintenance();
  }
  return 0;
}

namespace {
static std::wstring StateArgs(const std::wstring& command) {
  return command + L" --rime-user-dir " + QuoteArg(WeaselUserDataPath().wstring());
}
static std::wstring BeginNative(const wchar_t* phase) {
  auto result = RunProcess(QiwoSyncToolPath(), StateArgs(L"native-task --phase " + std::wstring(phase)));
  auto id = result.output;
  id.erase(std::remove_if(id.begin(), id.end(), [](wchar_t c) { return c == L'\r' || c == L'\n'; }), id.end());
  return result.exit_code == 0 && id.size() == 64 ? id : L"";
}
static bool NativePhase(const std::wstring& id, const wchar_t* phase) {
  return RunProcess(QiwoSyncToolPath(), StateArgs(L"native-task --id " + id + L" --phase " + phase)).exit_code == 0;
}
static std::wstring BeginApply(const wchar_t* kind) {
  auto result = RunProcess(QiwoSyncToolPath(), StateArgs(L"apply-state --kind " + std::wstring(kind)));
  auto id = result.output;
  id.erase(std::remove_if(id.begin(), id.end(), [](wchar_t c) { return c == L'\r' || c == L'\n'; }), id.end());
  return result.exit_code == 0 && id.size() == 64 ? id : L"";
}
static bool CompleteApply(const std::wstring& id, bool ok, bool cancelled) {
  if (id.empty()) return false;
  return RunProcess(QiwoSyncToolPath(), StateArgs(L"apply-state --complete " + id +
      L" --outcome " + (ok ? L"succeeded" : cancelled ? L"cancelled" : L"failed"))).exit_code == 0;
}
static bool RunServerSync(weasel::Client& client, const std::filesystem::path& cancel_file,
                          const std::function<void()>& started) {
  for (;;) {
    if (std::filesystem::exists(cancel_file)) return false;
    if (!client.Connect()) return false;
    auto status = client.SyncControl(1);
    if (status == 3) return false;
    if (status == 2) { started(); break; }
    Sleep(200); // preserve the queued task while input remains active
  }
  for (;;) {
    Sleep(100);
    if (!client.Connect()) return false;
    auto status = client.SyncControl(2);
    if (status == 1) return true;
    if (status != 2) return false;
    // Ignore cancellation until an already-started native merge safely finishes.
  }
}
}

int Configurator::SyncUserData() { return SyncWebDav(false); }
int Configurator::SyncUserDict() { return SyncWebDav(true); }

int Configurator::MergePending() { return SyncWebDav(true, true); }

int Configurator::SyncWebDav(bool user_dict_only, bool merge_only) {
  HANDLE mutex = CreateMutex(NULL, TRUE, L"QiwoDeployerMutex");
  if (!mutex) return 1;
  if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(mutex); return 5; }
  struct Release { HANDLE handle; ~Release() { CloseHandle(handle); } } release{mutex};
  weasel::Client client;
  if (!client.Connect() || client.SyncControl(0) != 0x51535731) return 1;
  auto settings = LoadQiwoWebDavSettings();
  auto remote_url = GetEnvVar(L"QIWO_WEBDAV_URL");
  if (remote_url.empty()) remote_url = BuildQiwoRemoteUrl(settings);
  if ((!merge_only && remote_url.empty()) || !std::filesystem::exists(QiwoSyncToolPath())) return 1;
  auto device_id = ResolveQiwoDeviceId(settings.device_id);
  QiwoInstallationHelper::Ensure(WeaselUserDataPath().u8string(), wtou8(device_id));
  auto begun = RunProcess(QiwoSyncToolPath(), StateArgs(merge_only ? L"native-task --phase waiting-merge" : L"native-task"));
  auto id = begun.output;
  id.erase(std::remove_if(id.begin(), id.end(), [](wchar_t c) { return c == L'\r' || c == L'\n'; }), id.end());
  if (begun.exit_code != 0 || id.size() != 64) return 1;
  const auto cancel_file = WeaselUserDataPath() / L".qiwo-sync" / L"native-cancel" / id;
  auto phase = [&](const wchar_t* value) {
    return RunProcess(QiwoSyncToolPath(), StateArgs(L"native-task --id " + id + L" --phase " + value)).exit_code == 0;
  };
  if (merge_only) {
    auto pending = RunProcess(QiwoSyncToolPath(), StateArgs(L"sync-state --pending merge"));
    if (pending.exit_code == 10) { phase(L"succeeded"); return 0; }
    if (pending.exit_code != 0) { phase(L"failed"); return 1; }
    auto token = BeginApply(L"merge");
    bool ok = !token.empty() && RunServerSync(client, cancel_file, [&] { phase(L"merging"); });
    ok = CompleteApply(token, ok, std::filesystem::exists(cancel_file)) && ok;
    const bool cancelled = std::filesystem::exists(cancel_file);
    phase(cancelled ? L"cancelled" : ok ? L"succeeded" : L"failed");
    return cancelled ? 4 : ok ? 0 : 1;
  }
  // sync_user_data imports any pending cache from an earlier interrupted task
  // while exporting. Capture and acknowledge only that exact generation.
  auto export_token = BeginApply(L"merge");
  bool export_ok = !export_token.empty() && RunServerSync(client, cancel_file, [&] { phase(L"exporting"); });
  if (!CompleteApply(export_token, export_ok, std::filesystem::exists(cancel_file)) || !export_ok) {
    phase(std::filesystem::exists(cancel_file) ? L"cancelled" : L"failed"); return 1;
  }
  phase(L"network"); // Rime remains running; no StartMaintenance/EndMaintenance.
  std::wstring args = user_dict_only ? L"sync-user-dict " : L"sync ";
  args += CommonQiwoArgs(device_id) + L" --remote-url " + QuoteArg(remote_url) + L" --json";
  auto username = GetEnvVar(L"QIWO_WEBDAV_USERNAME");
  if (username.empty()) username = settings.username;
  if (!username.empty()) args += L" --username " + QuoteArg(username);
  auto previous_password = GetEnvVar(L"QIWO_WEBDAV_PASSWORD");
  if (previous_password.empty() && !settings.password.empty())
    SetEnvironmentVariableW(L"QIWO_WEBDAV_PASSWORD", settings.password.c_str());
  if (!GetEnvVar(L"QIWO_WEBDAV_PASSWORD").empty()) args += L" --password-env QIWO_WEBDAV_PASSWORD";
  auto previous_task = GetEnvVar(L"QIWO_NATIVE_TASK_ID");
  SetEnvironmentVariableW(L"QIWO_NATIVE_TASK_ID", id.c_str());
  const auto network = RunProcess(QiwoSyncToolPath(), args, cancel_file);
  SetEnvironmentVariableW(L"QIWO_NATIVE_TASK_ID", previous_task.empty() ? nullptr : previous_task.c_str());
  SetEnvironmentVariableW(L"QIWO_WEBDAV_PASSWORD", previous_password.empty() ? nullptr : previous_password.c_str());
  auto notice = RunProcess(QiwoSyncToolPath(), StateArgs(L"sync-state --notify-deploy"));
  if (notice.exit_code == 0 && client.Connect()) client.TrayCommand(0x7e10);
  if (std::filesystem::exists(cancel_file)) { phase(L"cancelled"); return 4; }
  auto pending = RunProcess(QiwoSyncToolPath(), StateArgs(L"sync-state --pending merge"));
  bool merge_ok = pending.exit_code == 10;
  if (pending.exit_code == 0) {
    phase(L"waiting-merge");
    auto merge_token = BeginApply(L"merge");
    merge_ok = !merge_token.empty() && RunServerSync(client, cancel_file, [&] { phase(L"merging"); });
    merge_ok = CompleteApply(merge_token, merge_ok, std::filesystem::exists(cancel_file)) && merge_ok;
  }
  if (std::filesystem::exists(cancel_file)) { phase(L"cancelled"); return 4; }
  const bool ok = network.exit_code == 0 && merge_ok;
  phase(ok ? L"succeeded" : L"failed");
  // Configuration and dictionary events remain pending until explicit deployment.
  return ok ? 0 : 1;
}

int Configurator::SyncSettings() {
  WebDavSettingsDialog dlg;
  INT_PTR result = dlg.DoModal();
  if (result == -1) {
    MessageBoxW(NULL, L"Failed to create WebDAV settings dialog.",
                get_weasel_ime_name().c_str(), MB_ICONERROR | MB_OK);
  }
  return 0;
}

int Configurator::InitFrost() {
  auto sync_tool = QiwoSyncToolPath();
  if (!std::filesystem::exists(sync_tool)) {
    LOG(WARNING) << "qiwo-rime-sync.exe not found; skipping rime-frost init.";
    return 0;
  }

  // The bundled data is staged flat into the shared data directory, so that is
  // what init-frost reads. It used to live one level deeper, in
  // <shared>\rime-frost\, where librime could not resolve it -- which is why
  // init-frost had to copy the whole tree into the user directory.
  auto frost_dir = WeaselSharedDataPath();
  if (!std::filesystem::exists(frost_dir / L"rime_frost.schema.yaml")) {
    LOG(WARNING) << "bundled rime data not found in shared data dir; skipping "
                    "rime-frost init.";
    return 0;
  }

  std::wstring args = L"init-frost ";
  args += CommonQiwoArgs();
  args += L" --frost-dir ";
  args += QuoteArg(frost_dir.wstring());

  auto process_result = RunProcess(sync_tool, args);
  int ret = process_result.exit_code;
  if (ret != 0) {
    LOG(ERROR) << "rime-frost init failed: " << ret;
    if (!process_result.output.empty()) {
      LOG(ERROR) << wtou8(process_result.output);
    }
  } else if (!process_result.output.empty()) {
    // NOTE: LOG() is compiled out unless WEASEL_ENABLE_LOGGING is defined, so
    // in release builds none of this reaches a file. The durable record is
    // written by the tool itself: %TEMP%\qiwo-init-frost.log, one line per run
    // (what it checked, which stale copies it moved out of the user directory).
    LOG(INFO) << "rime-frost init: " << wtou8(process_result.output);
  }
  return ret;
}


int Configurator::SyncApplyCapability() {
  weasel::Client client;
  if (!client.Connect() || client.SyncControl(0) != 0x51535731) return 1;
  auto result = RunProcess(QiwoSyncToolPath(), L"sync-apply-capability");
  if (result.exit_code || result.output.find(L"qiwo-sync-apply-v1") != 0) return 1;
  const char protocol[] = "qiwo-sync-apply-v1\n";
  DWORD written = 0;
  return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), protocol, sizeof(protocol) - 1, &written, NULL) ? 0 : 1;
}

int Configurator::CleanupCapability() {
  auto tool = QiwoSyncToolPath();
  if (!std::filesystem::exists(tool)) return 1;
  auto result = RunProcess(tool, L"cleanup-capability");
  if (result.exit_code || result.output.find(L"qiwo-cleanup-v2") != 0) return 1;
  const char protocol[] = "qiwo-cleanup-v2\n";
  DWORD written = 0;
  return WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), protocol, sizeof(protocol) - 1, &written, NULL) ? 0 : 1;
}

int Configurator::CleanupResiduals(const std::wstring& id) {
  if (id.size() != 64 || id.find_first_not_of(L"0123456789abcdef") != std::wstring::npos) return 3;
  HANDLE gate = CreateMutex(NULL, TRUE, L"QiwoDeployerMutex");
  if (!gate) return 1;
  if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(gate); return 1; }
  weasel::Client client;
  if (!client.Connect()) { CloseHandle(gate); return 1; }
  int result = 1;
  try {
    auto settings = LoadQiwoWebDavSettings();
    auto url = BuildQiwoRemoteUrl(settings);
    auto tool = QiwoSyncToolPath();
    if (!url.empty() && std::filesystem::exists(tool)) {
      std::wstring args = L"cleanup-residuals ";
      args += CommonQiwoArgs(settings.device_id);
      args += L" --remote-url " + QuoteArg(url);
      if (!settings.username.empty()) args += L" --username " + QuoteArg(settings.username);
      auto previous = GetEnvVar(L"QIWO_WEBDAV_PASSWORD");
      if (!settings.password.empty()) SetEnvironmentVariableW(L"QIWO_WEBDAV_PASSWORD", settings.password.c_str());
      args += L" --password-env QIWO_WEBDAV_PASSWORD --request-id " + id;
      result = RunProcess(tool, args).exit_code;
      SetEnvironmentVariableW(L"QIWO_WEBDAV_PASSWORD", previous.empty() ? NULL : previous.c_str());
    }
  } catch (...) { result = 1; }
  CloseHandle(gate);
  return result;
}
