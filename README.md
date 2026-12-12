# 齐我输入法 · Windows

> **开源声明与上游说明**
>
> 本项目基于 [rime/weasel](https://github.com/rime/weasel) 二次开发，遵循上游的 [GNU GPL-3.0](LICENSE.txt)。
> 在上游基础上，我们集成了齐我词库、WebDAV 跨端同步和伴侣端（齐我助手），并优化了 Windows 安装器。

Qiwo Input Method for Windows —— 基于 [RIME | 中州韵输入法引擎](https://rime.im)
的 TSF 输入法，派生自 [rime/weasel](https://github.com/rime/weasel)（小狼毫）。

授权条款：GPLv3

## 安装

从 [qiwo-releases](https://github.com/LeaWron/qiwo-releases/releases) 下载
`win-v*` 的 `qiwo-<版本>-installer.exe` 并运行。

单个安装器内含 x64 与 32 位组件，按系统自动选择；ARM64 的 Windows 11 装 x64 那份。
安装目录记在注册表 `HKLM\Software\Qiwo` 的 `InstallDir`。

可与原版小狼毫共存安装，但两者共享 Rime 用户目录，**不建议同时运行**。
系统提示「未知发布者」属预期——未做代码签名。

装出来的主要程序：`QiwoServer.exe`（后台服务与候选窗）、
`QiwoDeployer.exe`（部署/同步/设置）、`QiwoSetup.exe`（安装后配置）、
`qiwo-companion.exe`（齐我助手，随包分发，不需单独下载）。

## 托盘菜单

中/英切换、重新部署、同步、同步设置、词典管理、用户文件夹、安装目录、
日志目录、设置、**检查更新**、齐我助手、论坛/主页、重启服务、退出。

「检查更新」走 WinSparkle，读
[`appcast/win.xml`](https://github.com/LeaWron/qiwo-releases/blob/main/appcast/win.xml)，
点一下就下载安装完。测试通道在注册表 `HKCU\Software\Qiwo` 下把
`UpdateChannel` 设为 `testing` 启用，读 `appcast/win-testing.xml`。

## 与上游小狼毫的差别

- **自带数据**：内置[白霜拼音](https://github.com/gaboolic/rime-frost)
  （经 qiwo-rime-data 整理），装完即用。
- **WebDAV 同步**：链接 `qiwo-sync-core`，与 macOS / Linux / Android 共用同一套
  同步协议与配置文件（`<Rime 用户目录>\.qiwo-sync\webdav.ini`）。
  密码经 DPAPI 加密后写入 `password_dpapi`，不落明文。
  自动与手动同步均同步学习快照、`*.custom.yaml` 和 `custom_phrase.txt`；
  学习快照按需合并，自定义配置和短语变更保留待部署，由用户手动部署。
  设备 ID 统一规范化后用于本机快照目录和上传，避免大写设备名导致快照漏传。
- **中英数字自动空格**：链接 `qiwo-input-format-core`，默认关闭，
  由 `switcher/save_options` 记忆开关状态。
- **桌面助手**：托盘可拉起 `qiwo-companion`，承载现代设置界面。
- **品牌与路径**：产品名、注册表项、可执行文件名全部改为 Qiwo，
  与小狼毫互不冲突。

## 从源码构建

见 [`build.bat`](build.bat)。需要 Visual Studio（含 C++ 桌面开发与 ATL/MFC）、
CMake、Rust。Rust 侧要装齐 `x86_64-pc-windows-msvc`、`i686-pc-windows-msvc`、
`aarch64-pc-windows-msvc` 三个 target——两个 core 各自带 `rust-toolchain.toml`
钉版本，而 rustup 按当前目录解析工具链，target 得在各 crate 目录里分别装，
否则 i686/ARM64 编译会报 `E0463 can't find crate for std`。

```bat
git submodule update --init --recursive
build.bat
```

`test/` 下是源码断言式的测试（跨端行为一致性、默认值、打包路径、
安装器与数据目录的覆盖关系），CI 会跑。

## 发布

打 `win-v<版本>` tag 触发 `qiwo-release.yml`：构建安装器 →
取最新 `companion-v*` 的绿色版助手一起打包 → 发布到 qiwo-releases →
`update-appcast.yml` 在 release 发布后改写 `appcast/win.xml`。

## 致谢

派生自 [rime/weasel](https://github.com/rime/weasel)，
构建于 [librime](https://github.com/rime/librime) 之上，
默认方案来自 [rime-frost](https://github.com/gaboolic/rime-frost)，
更新框架为 [WinSparkle](https://github.com/vslavik/winsparkle)。

### 助手发布基线

内置齐我助手由 `companion.lock.json` 固定通用版本及源码提交。构建从三端齐全的正式通用发布下载，校验发布清单和 SHA-256；取用失败会停止发布，不再选择各自的“最新版本”或省略助手。更新基线时同步各端锁文件。

同步内容管理已接入本体：助手先生成预览，再由原生任务执行共享 `cleanup-residuals` 命令，备份后清理所选旧设备快照，并保留学习词库。清理与本机同步、部署互斥；其他设备须按助手提示暂停。旧版本助手或输入法需一并升级。

清理接口使用 `qiwo-cleanup-v2`，支持按预览任务 ID 取消；须与通用助手 0.1.12 一同分发。
