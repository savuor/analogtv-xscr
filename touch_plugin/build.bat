@echo off
REM Blue Rectangle TOP Plugin - Build Script
REM This script automates the build process

setlocal enabledelayedexpansion

echo.
echo ========================================
echo Blue Rectangle TOP Plugin Builder
echo ========================================
echo.

REM Check if cmake is available
cmake --version >nul 2>&1
if errorlevel 1 (
    echo ERROR: CMake not found!
    echo Please install CMake from: https://cmake.org/download/
    pause
    exit /b 1
)

REM Set TouchDesigner installation path
set "TD_INSTALLATION_PATH=C:\Program Files\Derivative\TouchDesigner"

echo Checking TouchDesigner installation...
if not exist "%TD_INSTALLATION_PATH%" (
    echo ERROR: TouchDesigner not found at: %TD_INSTALLATION_PATH%
    echo.
    echo Please install TouchDesigner or set TD_INSTALLATION_PATH to your installation directory.
    echo.
    pause
    exit /b 1
)
echo ✓ TouchDesigner found at: %TD_INSTALLATION_PATH%

REM Create build directory if it doesn't exist
if not exist "build" (
    echo Creating build directory...
    mkdir build
)

cd build

REM Run CMake configuration with TouchDesigner path
echo.
echo Configuring CMake...
echo.
cmake .. -G "Visual Studio 17 2022" -DTD_INSTALLATION_PATH="%TD_INSTALLATION_PATH%"

if errorlevel 1 (
    echo.
    echo ERROR: CMake configuration failed!
    echo.
    echo Possible causes:
    echo - TouchDesigner not found at: %TD_INSTALLATION_PATH%
    echo - Missing Visual Studio C++ workload
    echo.
    echo If you have a different Visual Studio version, try:
    echo   cmake .. -G "Visual Studio 16 2019" -DTD_INSTALLATION_PATH="%TD_INSTALLATION_PATH%"
    echo.
    echo If TouchDesigner is in a different location, edit this file and change:
    echo   set "TD_INSTALLATION_PATH=C:\Program Files\Derivative\TouchDesigner"
    echo.
    pause
    cd ..
    exit /b 1
)

REM Build the plugin
echo.
echo Building plugin (Release configuration)...
echo.
cmake --build . --config Release

if errorlevel 1 (
    echo.
    echo ERROR: Build failed!
    echo.
    pause
    cd ..
    exit /b 1
)

echo.
echo ========================================
echo Build Successful!
echo ========================================
echo.

REM Deploy the DLL to TouchDesigner Plugins folder
set "PLUGINS_DIR=%USERPROFILE%\Documents\Derivative\Plugins"

echo Installing plugin to: %PLUGINS_DIR%
if not exist "%PLUGINS_DIR%" (
    mkdir "%PLUGINS_DIR%"
    echo Created plugins directory
)

set "DLL_SOURCE=%CD%\Release\BlueRectTOP.dll"
set "DLL_DEST=%PLUGINS_DIR%\BlueRectTOP.dll"

if exist "%DLL_SOURCE%" (
    copy "%DLL_SOURCE%" "%DLL_DEST%" >nul
    echo ✓ Plugin installed successfully!
    echo   Location: %DLL_DEST%
) else (
    echo ERROR: DLL not found at %DLL_SOURCE%
    pause
    cd ..
    exit /b 1
)

echo.
echo Next steps:
echo 1. Restart TouchDesigner
echo 2. Create a new TOP and search for "Bluerect"
echo 3. The plugin will draw a moving blue rectangle on input images
echo.
pause
cd ..
