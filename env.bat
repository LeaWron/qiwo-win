rem Customize your build environment and save the modified copy to env.bat

set WEASEL_ROOT=D:\work\AIGen\QiWoIM\qiwo-win

rem REQUIRED: path to Boost source directory
if not defined BOOST_ROOT set BOOST_ROOT=%WEASEL_ROOT%\deps\boost_1_84_0

set BJAM_TOOLSET=msvc
set PLATFORM_TOOLSET=v143
