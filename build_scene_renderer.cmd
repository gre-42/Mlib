cd /D "%~dp0" || exit /b

set BUILD_PREFIX=G
set CMAKE_OPTIONS=-DBUILD_TRIANGLE=OFF -DBUILD_SHARED_LIBS=ON -G Ninja
call build.cmd || exit /b
