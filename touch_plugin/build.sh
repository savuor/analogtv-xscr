#!/bin/bash
# Blue Rectangle TOP Plugin - Build Script (Linux/macOS)

echo ""
echo "========================================"
echo "Blue Rectangle TOP Plugin Builder"
echo "========================================"
echo ""

# Check if cmake is available
if ! command -v cmake &> /dev/null; then
    echo "ERROR: CMake not found!"
    echo "Please install CMake from: https://cmake.org/download/"
    exit 1
fi

# Create build directory if it doesn't exist
if [ ! -d "build" ]; then
    echo "Creating build directory..."
    mkdir build
fi

cd build

# Run CMake configuration
echo ""
echo "Configuring CMake..."
echo ""
cmake .. -G "Unix Makefiles"

if [ $? -ne 0 ]; then
    echo ""
    echo "ERROR: CMake configuration failed!"
    echo ""
    cd ..
    exit 1
fi

# Build the plugin
echo ""
echo "Building plugin (Release configuration)..."
echo ""
cmake --build . --config Release

if [ $? -ne 0 ]; then
    echo ""
    echo "ERROR: Build failed!"
    echo ""
    cd ..
    exit 1
fi

echo ""
echo "========================================"
echo "Build Successful!"
echo "========================================"
echo ""
echo "The compiled plugin is located at:"
echo "   $(pwd)/bin/BlueRectTOP.so (or .dylib on macOS)"
echo ""
echo "Next steps:"
echo "1. Copy the plugin to your TouchDesigner Plugins folder"
echo ""
echo "2. Restart TouchDesigner"
echo ""
echo "3. Create a new TOP and search for 'bluerect'"
echo ""

cd ..
