@echo off
setlocal
pushd "%~dp0.." || exit /b 1

rem Offline builds may only consume an existing package cache.
set "packages=-r conancenter --build=missing"
if "%~1"=="--offline" (
    set "packages=--no-remote --build=never"
) else if not "%~1"=="" (
    echo Usage: scripts\build-native.cmd [--offline] 1>&2
    popd
    exit /b 2
)

conan install . -pr:h conan/profiles/windows-msvc194-host -pr:b conan/profiles/windows-msvc194-build --lockfile=conan/windows-msvc194.lock %packages% || goto failure
call build\Release\generators\conanbuild.bat || goto failure
cmake -S . -B build/Release -G Ninja -DCMAKE_TOOLCHAIN_FILE=generators/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_DEFAULT_CMP0091=NEW || goto failure
cmake --build build/Release --parallel 4 || goto failure
popd
exit /b 0

:failure
popd
exit /b 1
