@echo off
REM Blue Rectangle TOP Plugin - Build Script
REM This script automates the build process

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

REM Create build directory if it doesn't exist
if not exist "build" (
    echo Creating build directory...
    mkdir build
)

cd build

REM Run CMake configuration
echo.
echo Configuring CMake...
echo.
cmake .. -G "Visual Studio 17 2022"

if errorlevel 1 (
    echo.
    echo ERROR: CMake configuration failed!
    echo.
    echo If you have a different Visual Studio version, try:
    echo   cmake .. -G "Visual Studio 16 2019"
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
echo The compiled plugin is located at:
echo   %CD%\bin\BlueRectTOP.dll
echo.
echo Next steps:
echo 1. Copy BlueRectTOP.dll to your TouchDesigner Plugins folder:
echo    %%APPDATA%%\Derivative\TouchDesigner\Plugins
echo.
echo 2. Restart TouchDesigner
echo.
echo 3. Create a new TOP and search for "Bluerect"
echo.
pause
cd ..
