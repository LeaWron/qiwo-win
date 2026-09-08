rem Portable: root = current directory (run from the repo/worktree root).
rem BOOST_ROOT / MAKENSIS may be preset by a driver script (worktree builds
rem reuse the main checkout's boost and NSIS); otherwise default to in-tree.
set WEASEL_ROOT=%CD%
if not defined BOOST_ROOT set BOOST_ROOT=%WEASEL_ROOT%\deps\boost_1_84_0
set BJAM_TOOLSET=msvc
set PLATFORM_TOOLSET=v143
if not defined MAKENSIS set MAKENSIS=%WEASEL_ROOT%\deps\nsis\nsis-3.08\makensis.exe
