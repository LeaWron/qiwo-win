#include "stdafx.h"
#include "WeaselServerApp.h"
#include <filesystem>

WeaselServerApp::WeaselServerApp()
    : m_handler(std::make_unique<RimeWithWeaselHandler>(&m_ui)),
      tray_icon(m_ui) {
  // m_handler.reset(new RimeWithWeaselHandler(&m_ui));
  m_server.SetRequestHandler(m_handler.get());
  SetupMenuHandlers();
}

WeaselServerApp::~WeaselServerApp() {
  StopAutoSync();
  if (m_autoSyncProcess) CloseHandle(m_autoSyncProcess);
}

VOID CALLBACK WeaselServerApp::AutoSyncTimerProc(HWND hwnd,
                                                 UINT,
                                                 UINT_PTR id,
                                                 DWORD) {
  auto* self =
      reinterpret_cast<WeaselServerApp*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
  if (self) {
    self->OnAutoSyncTick();
  }
}

void WeaselServerApp::OnAutoSync() {
  const auto program = install_dir() / L"QiwoDeployer.exe";
  SHELLEXECUTEINFOW launch{};
  launch.cbSize = sizeof(launch);
  launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
  launch.lpFile = program.c_str();
  launch.lpParameters = L"/sync";
  launch.nShow = SW_HIDE;
  if (ShellExecuteExW(&launch)) m_autoSyncProcess = launch.hProcess;

}

// 每分钟自检：现读 INI（齐我助手等外部修改即时生效，无需重启服务），
// 到期执行个人数据层同步（学习快照、自定义配置和短语），配置仍需手动部署
void WeaselServerApp::OnAutoSyncTick() {
  if (m_autoSyncProcess) {
    if (WaitForSingleObject(m_autoSyncProcess, 0) != WAIT_OBJECT_0) return;
    DWORD result = 1;
    GetExitCodeProcess(m_autoSyncProcess, &result);
    CloseHandle(m_autoSyncProcess); m_autoSyncProcess = nullptr;
    if (result != 5) m_lastAutoSyncTick = GetTickCount64();
  }
  auto ini_path = WeaselUserDataPath() / L".qiwo-sync" / L"webdav.ini";
  bool auto_sync =
      GetPrivateProfileIntW(L"webdav", L"auto_sync", 0, ini_path.c_str()) != 0;
  if (!auto_sync)
    return;

  int interval_minutes = GetPrivateProfileIntW(
      L"webdav", L"sync_interval_minutes", 60, ini_path.c_str());
  if (interval_minutes <= 0)
    return;

  ULONGLONG now = GetTickCount64();
  if (now - m_lastAutoSyncTick <
      static_cast<ULONGLONG>(interval_minutes) * 60 * 1000)
    return;

  HANDLE gate = OpenMutexW(SYNCHRONIZE, FALSE, L"QiwoDeployerMutex");
  const bool occupied = gate || GetLastError() != ERROR_FILE_NOT_FOUND;
  if (gate) CloseHandle(gate);
  if (occupied) return; // keep the due task queued and recheck on the next tick
  OnAutoSync();
}

void WeaselServerApp::StartAutoSync() {
  StopAutoSync();
  // 启动时刻起算，首个间隔到期才同步
  m_lastAutoSyncTick = GetTickCount64();
  m_nAutoSyncTimerId =
      SetTimer(m_server.GetHWnd(), 1, 60 * 1000, AutoSyncTimerProc);
  SetWindowLongPtr(m_server.GetHWnd(), GWLP_USERDATA,
                   reinterpret_cast<LONG_PTR>(this));
}

void WeaselServerApp::StopAutoSync() {
  if (m_nAutoSyncTimerId != 0) {
    KillTimer(m_server.GetHWnd(), m_nAutoSyncTimerId);
    m_nAutoSyncTimerId = 0;
  }
}

int WeaselServerApp::Run() {
  if (!m_server.Start())
    return -1;

  // win_sparkle_set_appcast_url("http://localhost:8000/weasel/update/appcast.xml");
  win_sparkle_set_registry_path("Software\\Qiwo\\Updates");
  if (GetThreadUILanguage() ==
      MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL))
    win_sparkle_set_lang("zh-TW");
  else if (GetThreadUILanguage() ==
           MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED))
    win_sparkle_set_lang("zh-CN");
  else
    win_sparkle_set_lang("en");
  win_sparkle_init();
  m_ui.Create(m_server.GetHWnd());

  m_handler->Initialize();
  m_handler->OnUpdateUI([this]() { tray_icon.Refresh(); });

  tray_icon.Create(m_server.GetHWnd());
  tray_icon.Refresh();

  StartAutoSync();

  int ret = m_server.Run();

  StopAutoSync();

  m_handler->Finalize();
  m_ui.Destroy();
  tray_icon.RemoveIcon();
  win_sparkle_cleanup();

  return ret;
}

void WeaselServerApp::SetupMenuHandlers() {
  std::filesystem::path dir = install_dir();
  m_server.AddMenuHandler(0x7e10, [this] {
    return tray_icon.ShowBalloon(L"同步更新了配置或词典。请在齐我助手中查看变更并手动部署。", L"齐我输入法") != FALSE;
  });
  m_server.AddMenuHandler(ID_WEASELTRAY_QUIT,
                          [this] { return m_server.Stop() == 0; });
  m_server.AddMenuHandler(ID_WEASELTRAY_DEPLOY,
                          std::bind(execute, dir / L"QiwoDeployer.exe",
                                    std::wstring(L"/deploy")));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_SETTINGS,
      std::bind(execute, dir / L"QiwoDeployer.exe", std::wstring()));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_DICT_MANAGEMENT,
      std::bind(execute, dir / L"QiwoDeployer.exe", std::wstring(L"/dict")));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_SYNC,
      std::bind(execute, dir / L"QiwoDeployer.exe", std::wstring(L"/sync")));
  // WebDAV 同步设置对话框已退役出菜单（QiwoDeployer /sync-settings 仍可用），
  // 设置职责由齐我助手承接
  m_server.AddMenuHandler(ID_WEASELTRAY_QIWO_COMPANION, [dir] {
    // 优先随安装包内置的助手；其次助手自记的 CompanionPath（独立安装或
    // 开发版首次运行时写入 HKCU\Software\Qiwo）；都没有则打开下载页
    auto bundled = dir / L"qiwo-companion.exe";
    if (std::filesystem::exists(bundled)) {
      return execute(bundled, std::wstring());
    }
    std::wstring companion;
    auto ret = RegGetStringValue(HKEY_CURRENT_USER, L"Software\\Qiwo",
                                 L"CompanionPath", companion);
    if (!ret && !companion.empty() &&
        std::filesystem::exists(std::filesystem::path(companion))) {
      return execute(companion, std::wstring());
    }
    return open(L"https://github.com/LeaWron/qiwo-releases");
  });
  m_server.AddMenuHandler(ID_WEASELTRAY_WIKI,
                          std::bind(open, L"https://rime.im/docs/"));
  m_server.AddMenuHandler(ID_WEASELTRAY_HOMEPAGE,
                          std::bind(open, L"https://rime.im/"));
  m_server.AddMenuHandler(ID_WEASELTRAY_FORUM,
                          std::bind(open, L"https://rime.im/discuss/"));
  m_server.AddMenuHandler(ID_WEASELTRAY_CHECKUPDATE, check_update);
  m_server.AddMenuHandler(ID_WEASELTRAY_INSTALLDIR, std::bind(explore, dir));
  m_server.AddMenuHandler(ID_WEASELTRAY_USERCONFIG,
                          std::bind(explore, WeaselUserDataPath()));
  m_server.AddMenuHandler(ID_WEASELTRAY_LOGDIR,
                          std::bind(explore, WeaselLogPath()));
}
