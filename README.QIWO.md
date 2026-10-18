# Qiwo Weasel

This directory is the Qiwo working copy of upstream `weasel`.

The upstream submodule at `../weasel` is kept as a reference only. Qiwo-specific
changes happen here.

## Current Qiwo changes

- display name is changed to `Qiwo Input Method` / `齐我输入法`
- bundled icons are replaced with Qiwo Windows icon assets
- `default.custom.yaml` defaults to `rime_frost` on first setup
- installer staging copies bundled `rime-frost` into `data/rime-frost`
- installer staging publishes `qiwo-rime-sync` into `qiwo-sync`
- `QiwoDeployer.exe /sync` runs WebDAV sync for learning snapshots,
  `*.custom.yaml` and `custom_phrase.txt`; automatic sync uses this same path
- Learning snapshots are merged when changed. Configuration changes remain
  pending until explicit deployment; sync never automatically redeploys Rime
- `QiwoDeployer.exe /sync-user-dict` remains a dictionary-only compatibility command
- tray and TSF language bar menus expose WebDAV sync settings
- `Ctrl+grave` / `F4` Rime switcher exposes the Qiwo auto spacing option

## WebDAV settings

Open the tray menu or the TSF language bar menu, then choose
`WebDAV sync settings`. The dialog stores settings under the Rime user folder:

```text
.qiwo-sync/webdav.ini
```

The saved fields are:

```ini
[webdav]
server_url=https://dav.example.com
remote_path=qiwo-rime-sync
username=name
password=password
device_id=windows-main
```

Environment variables still override saved settings when present:

```powershell
$env:QIWO_WEBDAV_URL = "https://dav.example.com/qiwo-rime-sync"
$env:QIWO_WEBDAV_USERNAME = "name"
$env:QIWO_WEBDAV_PASSWORD = "password"
$env:QIWO_DEVICE_ID = "windows-main"
```

The username/password fields are optional if the WebDAV endpoint does not need
Basic auth.

## Input formatting

The `Ctrl+grave` / `F4` Rime switcher includes `中英数字自动空格`. Toggling it
changes subsequent committed text immediately. Weasel reads the live Rime option
`auto_commit_spacing`; if no switcher state has been saved yet, it falls back to
`input/auto_commit_spacing` in `weasel.yaml`, then defaults to enabled.

`rime-frost` stays an upstream schema resource. Qiwo injects the switcher entry
through generated `default.custom.yaml` and `rime_frost*.custom.yaml` patches;
the committed-text formatting is implemented by `qiwo-input-format-core`.
Existing custom YAML files are not overwritten; Qiwo only merges the missing
switcher/save-options patch entries it owns. When TSF can read the surrounding
document text, the formatter also handles spacing at the cursor boundary; if the
target application does not expose surrounding text, it still formats the current
commit text internally.

## Build notes

`build.bat` expects these repository-local submodules:

```text
qiwo-sync-core
rime-frost
```

When building Weasel, it publishes the sync CLI and stages `rime-frost` resources
before creating an installer.

For a self-contained Qiwo build on Windows, run:

```batch
build-qiwo.bat
build-qiwo.bat -NoDownloads # 如果已经有其他所需的组件
```

The wrapper downloads/stages Boost, prebuilt librime, portable NSIS, Qiwo sync,
and rime-frost data under this working copy before invoking the normal Weasel
build.

## Native sync validation on a local Windows host

After building the server, deployer, sync CLI and `TestWeaselIPC` for the same
architecture, run this from an elevated PowerShell with Windows OpenSSH Server
running and a system-wide Python installation:

```powershell
.\tools\test_safe_sync_local.ps1 -Platform x64 -Python python
```

The launcher uses a temporary standard account and loopback SSH session to keep
HKCU, the Rime directory and IPC separate from the normal desktop account.
It tests real manual snapshot uploads with an uppercase device ID, timer-driven
configuration/phrase sync, responsive input, pending deployment across restart,
and explicit deployment. Reports and disposable DAV evidence are saved under
`local-test-results/`. The account and temporary key are removed afterwards.
If Windows still holds the test profile open, the report records deferred profile
cleanup; remove that disposable profile after it unloads, typically after reboot.
The runtime fixture can also run directly in disposable CI with its original
`python tools/test_safe_sync_runtime.py` entry point.
