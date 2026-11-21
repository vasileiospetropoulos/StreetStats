@echo off
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo Visual Studio Installer vswhere.exe was not found.
    exit /b 1
)

set "VSINSTALL="
for /f "tokens=* delims=" %%I in ('"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VSINSTALL=%%I"
if not defined VSINSTALL (
    echo Visual Studio with the x64 C++ tools was not found.
    exit /b 1
)

set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1

set "CMAKE_DIR=%VSINSTALL%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
if not exist "%CMAKE_DIR%\cmake.exe" (
    echo Visual Studio CMake was not found.
    exit /b 1
)

set "BUILD_DRIVE="
for %%D in (Z Y X W V U T S R) do (
    if not defined BUILD_DRIVE if not exist "%%D:\" set "BUILD_DRIVE=%%D:"
)
if not defined BUILD_DRIVE (
    echo No free drive letter from R: through Z: is available for the temporary build path.
    exit /b 1
)

set "MAPPED=0"
set "PUSHED=0"
subst %BUILD_DRIVE% "%~dp0"
if errorlevel 1 goto :build_failed
set "MAPPED=1"

pushd "%BUILD_DRIVE%\"
if errorlevel 1 goto :build_failed
set "PUSHED=1"

set "BINARY_DIR=build\%BUILD_DRIVE:~0,1%"
"%CMAKE_DIR%\cmake.exe" -G "NMake Makefiles" -S . -B "%BINARY_DIR%" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :build_failed

"%CMAKE_DIR%\cmake.exe" --build "%BINARY_DIR%"
if errorlevel 1 goto :build_failed

"%CMAKE_DIR%\ctest.exe" --test-dir "%BINARY_DIR%" --output-on-failure
if errorlevel 1 goto :build_failed

if not exist build mkdir build
copy /Y "%BINARY_DIR%\StreetStats.asi" "build\StreetStats.asi" >nul
if errorlevel 1 goto :build_failed

popd
set "PUSHED=0"
subst %BUILD_DRIVE% /d
if errorlevel 1 exit /b 1
echo Build and core tests completed successfully.
exit /b 0

:build_failed
if "%PUSHED%"=="1" popd
if "%MAPPED%"=="1" subst %BUILD_DRIVE% /d >nul
exit /b 1
