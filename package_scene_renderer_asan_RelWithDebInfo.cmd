cd /D "%~dp0" || exit /b

set BUILD_PREFIX=A
set CMAKE_BUILD_TYPE=RelWithDebInfo
call package_scene_renderer.cmd || exit /b
