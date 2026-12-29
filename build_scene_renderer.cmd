cd /D "%~dp0" || exit /b

set "BUILD_PREFIX=G"
set "CMAKE_OPTIONS=^
    -DBUILD_TRIANGLE=OFF ^
    -DBUILD_SHARED_LIBS=ON ^
    -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%/scripts/buildsystems/vcpkg.cmake" ^
    -DVCPKG_TARGET_TRIPLET=x64-windows"

call build.cmd || exit /b
