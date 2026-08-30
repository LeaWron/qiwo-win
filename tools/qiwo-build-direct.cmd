@echo off
rem Direct build driver (ASCII only). Mirrors tools\build-qiwo.ps1 sequence
rem with everything explicit for reliable diagnostics.
rem Restore current-directory command resolution for all child processes
rem (some spawn environments exclude CWD, which breaks upstream scripts'
rem bare batch invocations like bootstrap.bat -> guess_toolset.bat).
set PATH=.;%PATH%
rem Qiwo versioning starts at its own 0.1.0; default to release-style
rem product version (no git hash suffix). Set QIWO_DEV=1 for hashed dev builds.
if not defined QIWO_DEV set RELEASE_BUILD=1
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64
if errorlevel 1 exit /b 1

set WEASEL_ROOT=D:\work\AIGen\QiWoIM\qiwo-win
set BOOST_ROOT=%WEASEL_ROOT%\deps\boost_1_84_0
set BJAM_TOOLSET=msvc
set PLATFORM_TOOLSET=v143
set QIWO_FROST_ROOT=%WEASEL_ROOT%\rime-frost
set MAKENSIS=%WEASEL_ROOT%\deps\nsis\nsis-3.08\makensis.exe

echo [direct] BOOST_ROOT=%BOOST_ROOT%
cd /d "%BOOST_ROOT%" || exit /b 1
if exist bin.v2 rmdir /s /q bin.v2
if not exist b2.exe call bootstrap.bat
if errorlevel 1 exit /b 1
set "QIWO_VCVARS=%VCINSTALLDIR%Auxiliary\Build\vcvarsall.bat"
set "QIWO_VCVARS=%QIWO_VCVARS:\=/%"
> project-config.jam echo import option ;
>> project-config.jam echo using msvc : 14.3 : "%QIWO_VCVARS%" ;
>> project-config.jam echo option.set keep-going : false ;

cd /d "%WEASEL_ROOT%" || exit /b 1
call build.bat boost weasel installer
exit /b %ERRORLEVEL%
