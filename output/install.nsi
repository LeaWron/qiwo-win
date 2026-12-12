; weasel installation script
!include FileFunc.nsh
!include LogicLib.nsh
!include MUI2.nsh
!include x64.nsh
!include winVer.nsh
!include "grammar-model.nsh"

!ifndef AtLeastWin11
!define AtLeastWin11 '${AtLeastBuild} 22000'
!endif

Unicode true

;--------------------------------
; General

!ifndef WEASEL_VERSION
!define WEASEL_VERSION 0.1.0
!endif

!ifndef WEASEL_BUILD
!define WEASEL_BUILD 0
!endif

; 固定子目录（不带版本）：配合 TSF DLL 改名让位实现原地升级——
; WinSparkle 重启路径恒定、不再积累旧版本目录（升级链自动迁移：
; 注册表 InstallDir 记的是基目录，旧 qiwo-X.Y.Z 子目录由升级流程清理）
!define WEASEL_ROOT $INSTDIR\qiwo
!define REG_UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Qiwo"

; The name of the installer
Name "齐我输入法 ${WEASEL_VERSION}"

; The file to write
OutFile "archives\qiwo-${PRODUCT_VERSION}-installer.exe"

VIProductVersion "${WEASEL_VERSION}.${WEASEL_BUILD}"
VIAddVersionKey /LANG=2052 "ProductName" "齐我输入法"
VIAddVersionKey /LANG=2052 "Comments" "Powered by RIME | 中州韻輸入法引擎"
VIAddVersionKey /LANG=2052 "CompanyName" "式恕堂"
VIAddVersionKey /LANG=2052 "LegalCopyright" "Copyleft RIME Developers"
VIAddVersionKey /LANG=2052 "FileDescription" "齊我輸入法"
VIAddVersionKey /LANG=2052 "FileVersion" "${WEASEL_VERSION}"

!define MUI_ICON ..\resource\weasel.ico
SetCompressor /SOLID lzma


; Request application privileges for Windows Vista
RequestExecutionLevel admin

;--------------------------------

; Pages

!insertmacro MUI_PAGE_LICENSE "LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

;--------------------------------

; Languages

!insertmacro MUI_LANGUAGE "TradChinese"
LangString DISPLAYNAME ${LANG_TRADCHINESE} "齊我輸入法"
LangString LNKFORMANUAL ${LANG_TRADCHINESE} "【齐我输入法】說明書"
LangString LNKFORSETTING ${LANG_TRADCHINESE} "【齐我输入法】輸入法設定"
LangString LNKFORDICT ${LANG_TRADCHINESE} "【齐我输入法】用戶詞典管理"
LangString LNKFORSYNC ${LANG_TRADCHINESE} "【齐我输入法】用戶資料同步"
LangString LNKFORWEBDAV ${LANG_TRADCHINESE} "【齐我输入法】WebDAV 同步設定"
LangString LNKFORDEPLOY ${LANG_TRADCHINESE} "【齐我输入法】重新部署"
LangString LNKFORSERVER ${LANG_TRADCHINESE} "齊我輸入法算法服務"
LangString LNKFORUSERFOLDER ${LANG_TRADCHINESE} "【齐我输入法】用戶文件夾"
LangString LNKFORAPPFOLDER ${LANG_TRADCHINESE} "【齐我输入法】程序文件夾"
LangString LNKFORUPDATER ${LANG_TRADCHINESE} "【齐我输入法】檢查新版本"
LangString LNKFORSETUP ${LANG_TRADCHINESE} "【齐我输入法】安裝選項"
LangString LNKFORUNINSTALL ${LANG_TRADCHINESE} "卸載齊我輸入法"
LangString CONFIRMATION ${LANG_TRADCHINESE} "安裝前，請先卸載舊版本的齊我輸入法。$\n$\n按下「確定」移除舊版本，按下「取消」放棄本次安裝。"
LangString SYSTEMVERSIONNOTOK ${LANG_TRADCHINESE} "您的系统不被支持，最低系統要求:Windows 8.1!"
LangString AUTOCHKUPDATE ${LANG_TRADCHINESE} "自動檢查版本更新？"

!insertmacro MUI_LANGUAGE "SimpChinese"
LangString DISPLAYNAME ${LANG_SIMPCHINESE} "齐我输入法"
LangString LNKFORMANUAL ${LANG_SIMPCHINESE} "【齐我输入法】说明书"
LangString LNKFORSETTING ${LANG_SIMPCHINESE} "【齐我输入法】输入法设定"
LangString LNKFORDICT ${LANG_SIMPCHINESE} "【齐我输入法】用户词典管理"
LangString LNKFORSYNC ${LANG_SIMPCHINESE} "【齐我输入法】用户资料同步"
LangString LNKFORWEBDAV ${LANG_SIMPCHINESE} "【齐我输入法】WebDAV 同步设置"
LangString LNKFORDEPLOY ${LANG_SIMPCHINESE} "【齐我输入法】重新部署"
LangString LNKFORSERVER ${LANG_SIMPCHINESE} "齐我输入法算法服务"
LangString LNKFORUSERFOLDER ${LANG_SIMPCHINESE} "【齐我输入法】用户文件夹"
LangString LNKFORAPPFOLDER ${LANG_SIMPCHINESE} "【齐我输入法】程序文件夹"
LangString LNKFORUPDATER ${LANG_SIMPCHINESE} "【齐我输入法】检查新版本"
LangString LNKFORSETUP ${LANG_SIMPCHINESE} "【齐我输入法】安装选项"
LangString LNKFORUNINSTALL ${LANG_SIMPCHINESE} "卸载齐我输入法"
LangString CONFIRMATION ${LANG_SIMPCHINESE} '安装前，请先卸载旧版本的齐我输入法。$\n$\n点击 "确定" 移除旧版本，或点击 "取消" 放弃本次安装。'
LangString SYSTEMVERSIONNOTOK ${LANG_SIMPCHINESE} "您的系統不被支持，最低系统要求:Windows 8.1!"
LangString AUTOCHKUPDATE ${LANG_SIMPCHINESE} "自动检查版本更新？"

!insertmacro MUI_LANGUAGE "English"
LangString DISPLAYNAME ${LANG_ENGLISH} "Qiwo Input Method"
LangString LNKFORMANUAL ${LANG_ENGLISH} "Qiwo Manual"
LangString LNKFORSETTING ${LANG_ENGLISH} "Qiwo Settings"
LangString LNKFORDICT ${LANG_ENGLISH} "Qiwo Dictionary Manager"
LangString LNKFORSYNC ${LANG_ENGLISH} "Qiwo WebDAV Sync"
LangString LNKFORWEBDAV ${LANG_ENGLISH} "Qiwo WebDAV Sync Settings"
LangString LNKFORDEPLOY ${LANG_ENGLISH} "Qiwo Deploy"
LangString LNKFORSERVER ${LANG_ENGLISH} "Qiwo Server"
LangString LNKFORUSERFOLDER ${LANG_ENGLISH} "Qiwo User Folder"
LangString LNKFORAPPFOLDER ${LANG_ENGLISH} "Qiwo App Folder"
LangString LNKFORUPDATER ${LANG_ENGLISH} "Qiwo Check for Updates"
LangString LNKFORSETUP ${LANG_ENGLISH} "Qiwo Installation Preference"
LangString LNKFORUNINSTALL ${LANG_ENGLISH} "Uninstall Qiwo"
; TSF DLL is loaded by every process with text input, so it can be neither
; deleted nor overwritten in place. Windows does allow renaming a mapped DLL:
; move the old one aside and write the new file to the original path. New
; processes pick up the new DLL immediately; already-running apps keep the old
; mapping until they restart. No system reboot needed (same trick commercial
; IMEs use). Only if even the rename fails do we fall back to the reboot flag.
; set to 1 only when a move-aside genuinely fails (the one case a reboot
; really is needed); Delete /REBOOTOK on locked leftovers also raises the
; NSIS reboot flag, which we clear at the end of the install section.
Var QiwoNeedReboot
Var QiwoDataBackup
Var QiwoOldData

; Keep a locked file in place. Upgrade cleanup must not delete it later.
!macro StageGrammarFile name
  ${If} ${FileExists} "$QiwoOldData\${name}"
    ClearErrors
    Rename "$QiwoOldData\${name}" "$QiwoDataBackup\${name}"
    ${If} ${Errors}
      DetailPrint "Cannot stage ${name}; keeping original in $QiwoOldData"
    ${EndIf}
  ${EndIf}
!macroend

; The directory page runs after .onInit, so the final volume is only known here.
!macro RestoreGrammarFile name failIfExists
  StrCpy $3 "$QiwoOldData\${name}"
  ${If} $QiwoDataBackup != ""
  ${AndIf} ${FileExists} "$QiwoDataBackup\${name}"
    StrCpy $3 "$QiwoDataBackup\${name}"
  ${EndIf}
  StrCpy $4 "$INSTDIR\data\${name}"
  ${If} $3 != $4
  ${AndIf} ${FileExists} "$3"
    ClearErrors
    Rename "$3" "$4"
    ${If} ${Errors}
      ; Copy just this file on a volume change. Never clobber a locked target.
      System::Call 'kernel32::CopyFileW(w r3, w r4, i ${failIfExists}) i .r5'
      ${If} $5 == 0
        DetailPrint "WARNING: Cannot restore ${name}. Original retained at $3. Continuing installation."
      ${Else}
        ClearErrors
        Delete "$3"
        ${If} ${Errors}
          DetailPrint "Restored ${name}; old copy remains at $3."
        ${EndIf}
      ${EndIf}
    ${EndIf}
  ${EndIf}
  ClearErrors
!macroend

!macro RenameAwayDll _root _name
  ${If} ${FileExists} "${_root}\${_name}"
    ClearErrors
    ; Move aside to a unique temp name: a fixed .old target collides with the
    ; still-locked leftover from the previous upgrade and falsely sets the
    ; reboot flag (seen upgrading to 0.2.6). Temp files are swept on the next
    ; natural reboot.
    GetTempFileName $R9 "${_root}"
    Delete $R9
    Rename "${_root}\${_name}" $R9
    ${If} ${Errors}
      StrCpy $QiwoNeedReboot "1"
      SetRebootFlag true
    ${Else}
      Delete /REBOOTOK $R9
    ${EndIf}
  ${EndIf}
!macroend

LangString CONFIRMATION ${LANG_ENGLISH} "Before installation, please uninstall the old version of Qiwo.$\n$\nPress 'OK' to remove the old version, or 'Cancel' to abort installation."
LangString SYSTEMVERSIONNOTOK ${LANG_ENGLISH} "Your system not supported, minimium system required: Windows 8.1!"
LangString AUTOCHKUPDATE ${LANG_ENGLISH} "Automatically check for updates?"

;--------------------------------

Function .onInit
  ; if not version >= 8.1, quit and MessageBox(if not silent)
  ${IfNot} ${AtLeastWin8.1}
    IfSilent toquit
    MessageBox MB_OK '$(SYSTEMVERSIONNOTOK)'
toquit:
    Quit
  ${EndIf}

  ReadRegStr $R0 HKLM "Software\Qiwo" "InstallDir"
  StrCmp $R0 "" 0 skip
  ; The default installation directory
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Qiwo"
    ${ElseIf} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Qiwo"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Qiwo"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      StrCpy $INSTDIR "$PROGRAMFILES64\Qiwo"
    ${Else}
      StrCpy $INSTDIR "$PROGRAMFILES\Qiwo"
    ${Endif}
  ${Endif}
skip:
  ReadRegStr $R0 HKLM \
  "Software\Microsoft\Windows\CurrentVersion\Uninstall\Qiwo" \
  "UninstallString"
  StrCmp $R0 "" done

  StrCpy $0 "Upgrade"
  IfSilent uninst 0
  MessageBox MB_OKCANCEL|MB_ICONINFORMATION "$(CONFIRMATION)" IDOK uninst
  Abort

uninst:
  ReadRegStr $R1 HKLM SOFTWARE\Qiwo "QiwoRoot"
  StrCmp $R1 "" done
  ExecWait '"$R1\QiwoServer.exe" /quit'
  Sleep 2500
  ExecWait '"$R1\QiwoSetup.exe" /u'

  ; Stage only the optional model and its settings, on the source volume.
  IfFileExists "$R1\data\${QIWO_MODEL_FILENAME}" 0 cleanup_old
  StrCpy $QiwoOldData "$R1\data"
  ClearErrors
  GetTempFileName $QiwoDataBackup "$QiwoOldData"
  IfErrors stage_unavailable
  Delete "$QiwoDataBackup"
  IfErrors stage_unavailable
  CreateDirectory "$QiwoDataBackup"
  IfErrors stage_unavailable
  !insertmacro StageGrammarFile "${QIWO_MODEL_FILENAME}"
  !insertmacro StageGrammarFile "qiwo_grammar.yaml"
  Goto cleanup_old
stage_unavailable:
  StrCpy $QiwoDataBackup ""
  DetailPrint "Cannot create grammar staging directory. Keeping originals in $QiwoOldData."
cleanup_old:
  ClearErrors
  ; Remove registry keys
  DeleteRegKey HKLM SOFTWARE\Qiwo
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Qiwo"
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "QiwoServer"
  ; recover back to 32bit view
  SetRegView 32
  ; Remove files and uninstaller
  Delete  "$R1\data\opencc\*.*"
  Delete  "$R1\data\preview\*.*"
  ; Leave root files in place: a failed Rename may have left the only copy.
  ; Bundled root files are refreshed by the main section.
  RMDir /r "$R1\data\cn_dicts"
  RMDir /r "$R1\data\cn_dicts_cell"
  RMDir /r "$R1\data\cn_dicts_common"
  RMDir /r "$R1\data\cn_dicts_wb"
  RMDir /r "$R1\data\en_dicts"
  RMDir /r "$R1\data\lua"
  RMDir /r "$R1\data\hotwords"
  ; pre-flatten layout: drops the stale 153MB tree when upgrading over an
  ; installation that still had the data\rime-frost directory.
  RMDir /r "$R1\data\rime-frost"
  !insertmacro RenameAwayDll "$R1" "rime.dll"
  !insertmacro RenameAwayDll "$R1" "WinSparkle.dll"
  !insertmacro RenameAwayDll "$R1" "qiwo-sync\qiwo-rime-sync.exe"
  RMDir /r "$R1\qiwo-sync"
  Delete  "$R1\*.*"
  RMDir   "$R1\data\opencc"
  RMDir   "$R1\data\preview"
  RMDir   "$R1\data"
  RMDir   "$R1"
  SetShellVarContext all
  Delete  "$SMPROGRAMS\$(DISPLAYNAME)\*.*"
  RMDir  "$SMPROGRAMS\$(DISPLAYNAME)"
  Sleep 800

done:
FunctionEnd

; Registry key to check for directory (so if you install again, it will
; overwrite the old one automatically)
InstallDirRegKey HKLM "Software\Qiwo" "InstallDir"

; The stuff to install
Section "Qiwo"

  SectionIn RO

  ; Write the new installation path into the registry
  ; redirect on 64 bit system
  ; HKLM SOFTWARE\WOW6432Node\Qiwo "InstallDir" "$INSTDIR"
  WriteRegStr HKLM SOFTWARE\Qiwo "InstallDir" "$INSTDIR"

  ; Reset INSTDIR for the new version
  StrCpy $INSTDIR "${WEASEL_ROOT}"

  IfFileExists "$INSTDIR\QiwoServer.exe" 0 +2
  ExecWait '"$INSTDIR\QiwoServer.exe" /quit'

  SetOverwrite try
  ; Set output path to the installation directory.
  SetOutPath $INSTDIR

  StrCmp $QiwoOldData "" program_files
  CreateDirectory "$INSTDIR\data"
  ; A mapped model may still be in place. Treat an unreadable file as busy.
  IfFileExists "$INSTDIR\data\${QIWO_MODEL_FILENAME}" 0 restore_model
  ClearErrors
  FileOpen $R5 "$INSTDIR\data\${QIWO_MODEL_FILENAME}" r
  IfErrors keep_model
  FileSeek $R5 0 END $R6
  FileClose $R5
  IfErrors keep_model
  StrCmp $R6 "0" 0 keep_model
  Delete "$INSTDIR\data\${QIWO_MODEL_FILENAME}"
restore_model:
  !insertmacro RestoreGrammarFile "${QIWO_MODEL_FILENAME}" 1
  IfFileExists "$INSTDIR\data\${QIWO_MODEL_FILENAME}" restore_config restore_done
keep_model:
  DetailPrint "Existing Wanxiang model is nonempty or in use; skipping replacement."
restore_config:
  !insertmacro RestoreGrammarFile "qiwo_grammar.yaml" 0
restore_done:
  ${If} $QiwoDataBackup != ""
    ; Non-recursive by design: any unmigrated file must survive.
    ClearErrors
    RMDir "$QiwoDataBackup"
    ${If} ${Errors}
      DetailPrint "Grammar backup retained at $QiwoDataBackup"
    ${EndIf}
  ${EndIf}
  ClearErrors

program_files:
  !insertmacro RenameAwayDll "$INSTDIR" "rime.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "WinSparkle.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwo-sync\qiwo-rime-sync.exe"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwo.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwox64.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwoARM.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwoARM64.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwoARM64X.dll"
  ; exe 同样可能被未及退出的旧进程占用（实证：WinSparkle 更新流程中
  ; /quit 与文件覆盖存在竞态，QiwoServer.exe 覆盖静默失败致版本不一致）
  !insertmacro RenameAwayDll "$INSTDIR" "QiwoServer.exe"
  !insertmacro RenameAwayDll "$INSTDIR" "QiwoDeployer.exe"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwo-companion.exe"
  File "LICENSE.txt"
  File "README.txt"
  File "7-zip-license.txt"
  File "7z.dll"
  File "7z.exe"
  File "COPYING-curl.txt"
  File "curl.exe"
  File "curl-ca-bundle.crt"
  File "rime-install.bat"
  File "rime-install-config.bat"
  File "start_service.bat"
  File "stop_service.bat"
  File /nonfatal "qiwo-companion.exe"
  File "qiwo.dll"
  ${If} ${RunningX64}
    File "qiwox64.dll"
  ${EndIf}
  ${If} ${IsNativeARM64}
    File /nonfatal "qiwoARM.dll"
    File /nonfatal "qiwoARM64.dll"
    File /nonfatal "qiwoARM64X.dll"
  ${EndIf}
  ; install x64 build for NativeARM64_WINDOWS11 and NativeAMD64_WINDOWS11
  ${If} ${AtLeastWin11} ; Windows 11 and above
    ${If} ${IsNativeARM64}
      File "QiwoDeployer.exe"
      File "QiwoServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${ElseIf} ${IsNativeAMD64}
      File "QiwoDeployer.exe"
      File "QiwoServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${Else}
      File "Win32\QiwoDeployer.exe"
      File "Win32\QiwoServer.exe"
      File "Win32\rime.dll"
      File "Win32\WinSparkle.dll"
    ${Endif}
  ; install x64 build for NativeAMD64_BELLOW_WINDOWS11
  ${Else} ; Windows 10 or bellow
    ${If} ${IsNativeAMD64}
      File "QiwoDeployer.exe"
      File "QiwoServer.exe"
      File "rime.dll"
      File "WinSparkle.dll"
    ${Else}
      File "Win32\QiwoDeployer.exe"
      File "Win32\QiwoServer.exe"
      File "Win32\rime.dll"
      File "Win32\WinSparkle.dll"
    ${Endif}
  ${Endif}

  File "QiwoSetup.exe"
  ; Qiwo sync CLI
  SetOutPath $INSTDIR\qiwo-sync
  File /nonfatal "qiwo-sync\*.*"
  ; shared data files -- this directory is librime's shared_data_dir
  SetOutPath $INSTDIR\data
  ; Protect both enabled and explicitly disabled settings when a model exists.
  ; The optional section can still enable it after verifying the local bytes.
  ${If} ${FileExists} "$INSTDIR\data\${QIWO_MODEL_FILENAME}"
  ${AndIf} ${FileExists} "$INSTDIR\data\qiwo_grammar.yaml"
    DetailPrint "Keeping existing grammar configuration."
  ${Else}
    File "data\qiwo_grammar.yaml"
  ${EndIf}
  File /x "qiwo_grammar.yaml" /x "qiwo_grammar.wanxiang.yaml" /x "qiwo_platform.desktop.yaml" "data\*.yaml"
  File /nonfatal "data\*.txt"
  File /nonfatal /x "${QIWO_MODEL_FILENAME}" "data\*.gram"
  ; GPL-3.0 license text and statement of modifications for the bundled data
  File /nonfatal "data\*.md"
  ; bundled Rime dictionaries and lua, staged flat by build.bat so librime can
  ; resolve them. They used to be installed under data\rime-frost\ instead --
  ; one level too deep for librime -- which is why init-frost had to copy the
  ; whole tree into %APPDATA%\Rime.
  SetOutPath $INSTDIR\data\cn_dicts
  File /nonfatal /r "data\cn_dicts\*.*"
  SetOutPath $INSTDIR\data\cn_dicts_cell
  File /nonfatal /r "data\cn_dicts_cell\*.*"
  SetOutPath $INSTDIR\data\hotwords
  File /r "data\hotwords\*.*"
  SetOutPath $INSTDIR\data\en_dicts
  File /nonfatal /r "data\en_dicts\*.*"
  SetOutPath $INSTDIR\data\lua
  File /nonfatal /r "data\lua\*.*"
  ; opencc data files -- librime's standard set overlaid with rime-frost's,
  ; which adds emoji / chinese_english / martian / moqi_chaifen
  SetOutPath $INSTDIR\data\opencc
  File "data\opencc\*.json"
  File "data\opencc\*.ocd*"
  File /nonfatal "data\opencc\*.txt"
  ; images
  SetOutPath $INSTDIR\data\preview
  File "data\preview\*.png"

  SetOutPath $INSTDIR

  ; test /T flag for zh_TW locale
  StrCpy $R2 "/i"
  ${GetParameters} $R0
  ClearErrors
  ${GetOptions} $R0 "/S" $R1
  IfErrors +2 0
  StrCpy $R2 "/s"
  ${GetOptions} $R0 "/T" $R1
  IfErrors +2 0
  StrCpy $R2 "/t"

  ExecWait '"$INSTDIR\QiwoSetup.exe" $R2'

  ; Write the uninstall keys for Windows
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayName" "$(DISPLAYNAME)"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayIcon" '"$INSTDIR\QiwoServer.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayVersion" "${WEASEL_VERSION}.${WEASEL_BUILD}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "Publisher" "Qiwo"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "URLInfoAbout" "https://github.com/LeaWron/qiwo-win"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "HelpLink" "https://github.com/LeaWron/qiwo-win"
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoRepair" 1
  WriteUninstaller "$INSTDIR\uninstall.exe"

  ; run as user...
  IfSilent deploy_silently
  ExecWait '"$INSTDIR\QiwoDeployer.exe" /install'
  GoTo deploy_done

  deploy_silently:
  ExecWait '"$INSTDIR\QiwoDeployer.exe" /deploy'
  deploy_done:

  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  ; Write autorun key
  WriteRegStr HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "QiwoServer" "$INSTDIR\QiwoServer.exe"
  ; option CheckForUpdates
  IfSilent DisableAutoCheckUpdate
  MessageBox MB_YESNO|MB_ICONINFORMATION "$(AUTOCHKUPDATE)" IDYES EnableAutoCheckUpdate
  DisableAutoCheckUpdate:
  WriteRegStr HKCU "Software\Qiwo\Updates" "CheckForUpdates" "0"
  GoTo end
  EnableAutoCheckUpdate:
  WriteRegStr HKCU "Software\Qiwo\Updates" "CheckForUpdates" "1"
  end:

  ; Old TSF DLLs renamed aside are still mapped by running apps; delete what
  ; we can now and let Windows sweep the rest on the next natural reboot.
  Delete /REBOOTOK "$INSTDIR\*.old"
  Delete /REBOOTOK "$INSTDIR\ns*.tmp"
  ; Deferred deletes above set the reboot flag by themselves; the upgrade is
  ; complete without a reboot unless a move-aside actually failed.
  ${If} $QiwoNeedReboot != "1"
    SetRebootFlag false
  ${EndIf}

SectionEnd

; Explicit opt-in only: the default/silent install performs no model network I/O.
Section /o "万象长句语法模型（联网下载 ~366 MB）" WanxiangGrammar
  AddSize 374931
  InitPluginsDir
  SetOutPath "$PLUGINSDIR"
  File /oname=install-grammar.ps1 "install-grammar.ps1"
  File /oname=grammar-model.yaml "grammar-model.yaml"
  SetDetailsView show
  DetailPrint "Checking optional Wanxiang grammar (SHA-256)..."
  nsExec::ExecToLog '"$SYSDIR\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$PLUGINSDIR\install-grammar.ps1" -DataDir "$INSTDIR\data" -DownloadUrl "${QIWO_MODEL_URL}" -ExpectedSha256 "${QIWO_MODEL_SHA256}" -ExpectedSize "${QIWO_MODEL_SIZE}" -GrammarConfig "$PLUGINSDIR\grammar-model.yaml"'
  Pop $0
  StrCmp $0 "0" grammar_installed grammar_failed
  grammar_installed:
    DetailPrint "Wanxiang grammar installed. Redeploying Qiwo."
    ClearErrors
    ExecWait '"$INSTDIR\QiwoDeployer.exe" /deploy' $0
    IfErrors grammar_deploy_failed
    StrCmp $0 "0" grammar_done grammar_deploy_failed
  grammar_deploy_failed:
    DetailPrint "Wanxiang deployment failed. Restoring the bundled offline grammar."
    SetOutPath "$INSTDIR\data"
    File "data\qiwo_grammar.yaml"
    ClearErrors
    ExecWait '"$INSTDIR\QiwoDeployer.exe" /deploy' $0
    IfErrors grammar_retry_needed
    StrCmp $0 "0" grammar_failed grammar_retry_needed
  grammar_retry_needed:
    DetailPrint "Offline configuration restored. Please retry deployment after installation."
    IfSilent grammar_done
    MessageBox MB_OK|MB_ICONEXCLAMATION "已恢复离线配置，请在安装完成后重试部署。"
    Goto grammar_done
  grammar_failed:
    DetailPrint "模型安装失败，已回退至默认离线模式，主程序安装不受影响"
    IfSilent grammar_done
    MessageBox MB_OK|MB_ICONEXCLAMATION "模型安装失败，已回退至默认离线模式，主程序安装不受影响"
  grammar_done:
  SetOutPath "$INSTDIR"
  ClearErrors
SectionEnd

; Start once, as the desktop user, after both mandatory and optional deploys.
Section -StartQiwoServer
  Exec '"$WINDIR\explorer.exe" "$INSTDIR\QiwoServer.exe"'
SectionEnd

; Optional section (can be disabled by the user)
Section "Start Menu Shortcuts"
  SetShellVarContext all
  CreateDirectory "$SMPROGRAMS\$(DISPLAYNAME)"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORMANUAL).lnk" "$INSTDIR\README.txt"
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETTING).lnk" "$INSTDIR\QiwoDeployer.exe" "" "$SYSDIR\shell32.dll" 21
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDICT).lnk" "$INSTDIR\QiwoDeployer.exe" "/dict" "$SYSDIR\shell32.dll" 6
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSYNC).lnk" "$INSTDIR\QiwoDeployer.exe" "/sync" "$SYSDIR\shell32.dll" 26
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORWEBDAV).lnk" "$INSTDIR\QiwoDeployer.exe" "/sync-settings" "$SYSDIR\shell32.dll" 26
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORDEPLOY).lnk" "$INSTDIR\QiwoDeployer.exe" "/deploy" "$SYSDIR\shell32.dll" 144
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSERVER).lnk" "$INSTDIR\QiwoServer.exe" "" "$INSTDIR\QiwoServer.exe" 0
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUSERFOLDER).lnk" "$INSTDIR\QiwoServer.exe" "/userdir" "$SYSDIR\shell32.dll" 126
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORAPPFOLDER).lnk" "$INSTDIR\QiwoServer.exe" "/weaseldir" "$SYSDIR\shell32.dll" 19
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUPDATER).lnk" "$INSTDIR\QiwoServer.exe" "/update" "$SYSDIR\shell32.dll" 13
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORSETUP).lnk" "$INSTDIR\QiwoSetup.exe" "" "$SYSDIR\shell32.dll" 162
  CreateShortCut "$SMPROGRAMS\$(DISPLAYNAME)\$(LNKFORUNINSTALL).lnk" "$INSTDIR\uninstall.exe" "" "$INSTDIR\uninstall.exe" 0

SectionEnd

;--------------------------------

; Uninstaller

Section "Uninstall"

  ExecWait '"$INSTDIR\QiwoServer.exe" /quit'

  ExecWait '"$INSTDIR\QiwoSetup.exe" /u'

  ; Remove registry keys
  DeleteRegKey HKLM SOFTWARE\Qiwo
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Qiwo"
  ; don't redirect on 64 bit system for auto run setting
  ${If} ${IsNativeARM64}
    SetRegView 64
  ${ElseIf} ${IsNativeAMD64}
    SetRegView 64
  ${Endif}
  DeleteRegValue HKLM "Software\Microsoft\Windows\CurrentVersion\Run" "QiwoServer"

  ; Remove files and uninstaller
  SetOutPath $TEMP
  Delete  "$INSTDIR\data\opencc\*.*"
  Delete  "$INSTDIR\data\preview\*.*"
  Delete  "$INSTDIR\data\*.*"
  RMDir /r "$INSTDIR\data\cn_dicts"
  RMDir /r "$INSTDIR\data\cn_dicts_cell"
  RMDir /r "$INSTDIR\data\cn_dicts_common"
  RMDir /r "$INSTDIR\data\cn_dicts_wb"
  RMDir /r "$INSTDIR\data\en_dicts"
  RMDir /r "$INSTDIR\data\lua"
  RMDir /r "$INSTDIR\data\hotwords"
  ; pre-flatten layout, see the note in the upgrade path above
  RMDir /r "$INSTDIR\data\rime-frost"
  !insertmacro RenameAwayDll "$INSTDIR" "rime.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "WinSparkle.dll"
  !insertmacro RenameAwayDll "$INSTDIR" "qiwo-sync\qiwo-rime-sync.exe"
  RMDir /r "$INSTDIR\qiwo-sync"
  Delete  "$INSTDIR\*.*"
  RMDir  "$INSTDIR\data\opencc"
  RMDir  "$INSTDIR\data\preview"
  RMDir  "$INSTDIR\data"
  RMDir  "$INSTDIR"
  SetShellVarContext all
  Delete  "$SMPROGRAMS\$(DISPLAYNAME)\*.*"
  RMDir  "$SMPROGRAMS\$(DISPLAYNAME)"

  ; Prompt reboot
  SetRebootFlag true

SectionEnd
