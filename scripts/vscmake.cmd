@echo off
setlocal

:: Find Visual Studio installation
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo vswhere not found, using cmake directly
    cmake %*
    exit /b %ERRORLEVEL%
)

:: Get VS installation path
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VS_PATH=%%i"

if not defined VS_PATH (
    echo Visual Studio not found, using cmake directly
    cmake %*
    exit /b %ERRORLEVEL%
)

:: Detect architecture
if "%PROCESSOR_ARCHITECTURE%"=="ARM64" (
    set "ARCH=arm64"
) else (
    set "ARCH=x64"
)

:: Setup VS environment and run cmake
call "%VS_PATH%\VC\Auxiliary\Build\vcvarsall.bat" %ARCH% >nul 2>&1
cmake %*
