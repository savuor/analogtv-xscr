# Build Instructions for Blue Rectangle TOP Plugin

## Overview

This folder contains a TouchDesigner C++ plugin that processes RGB images and draws an animated blue rectangle on top of them.

## Quick Start

### Step 1: Obtain TouchDesigner SDK Files

The plugin requires several header files from TouchDesigner's C++ API. These are typically located in the TouchDesigner installation directory.

**Copy these files to this directory:**

From `C:\Program Files\Derivative\TouchDesigner\Samples\CPlusPlus\CPUMemoryTOP\`:
- `TOP_CPlusPlusBase.h`
- `CPlusPlus_Common.h`

You may also need:
- `BitMaskFlags.h` (if referenced)

**Or use the include path in CMakeLists.txt:**

Modify the CMakeLists.txt to add the TouchDesigner include directory:

```cmake
target_include_directories(BlueRectTOP PRIVATE 
	"C:/Program Files/Derivative/TouchDesigner/Samples/CPlusPlus/CPUMemoryTOP"
)
```

### Step 2: Configure CMake

Open a terminal in the `touch_plugin` directory:

```bash
mkdir build
cd build
cmake .. -G "Visual Studio 16 2019"
```

**Note:** Replace "Visual Studio 16 2019" with your installed version:
- Visual Studio 2019: `"Visual Studio 16 2019"`
- Visual Studio 2022: `"Visual Studio 17 2022"`

### Step 3: Build the Plugin

```bash
cmake --build . --config Release
```

The compiled DLL will be located at: `build/bin/BlueRectTOP.dll`

## Alternative: Manual Compilation

If CMake is not available, you can build directly with Visual Studio:

1. Open Visual Studio
2. Create a new project → C++ → Dynamic Library (DLL)
3. Add files:
   - BlueRectTOP.h
   - BlueRectTOP.cpp
4. Add include paths:
   - Include the TouchDesigner SDK headers directory
5. Link against appropriate libraries (check TouchDesigner documentation)
6. Build → Release

## Installation

1. Place the compiled `BlueRectTOP.dll` in:
   ```
   C:\Users\<YourUsername>\AppData\Roaming\Derivative\TouchDesigner\Plugins
   ```

2. If that directory doesn't exist, create it

3. Restart TouchDesigner

4. Create a new TOP operator and search for "Bluerect" or "Blue Rectangle"

## Troubleshooting

### "TOP_CPlusPlusBase.h not found"

Make sure you've copied the header files from TouchDesigner samples or updated the include path in CMakeLists.txt

### Plugin doesn't appear in TouchDesigner

1. Verify the DLL was built successfully
2. Check the Plugins directory path
3. Try restarting TouchDesigner
4. Check TouchDesigner's error console for load errors

### Compilation errors about missing types

Ensure all TouchDesigner SDK headers are in the include path. You may need to include the entire TouchDesigner Samples/CPlusPlus directory.

## Plugin Features

- **Input:** RGB/RGBA image
- **Output:** Same image with blue 32x32 rectangle overlay
- **Animation:** Rectangle moves right, cycles every 5 seconds
- **Performance:** CPU-based processing suitable for most applications

## Next Steps

1. Build the plugin (see instructions above)
2. Install it in TouchDesigner
3. Create a TOP and connect an image input
4. Watch the blue rectangle animate across the image!

## File Structure

```
touch_plugin/
├── CMakeLists.txt           # Build configuration
├── BlueRectTOP.h            # Plugin class definition
├── BlueRectTOP.cpp          # Plugin implementation
├── README.md                # Feature documentation
├── BUILD.md                 # Build instructions (this file)
└── build/                   # Created after running cmake
    └── bin/
        └── BlueRectTOP.dll  # Compiled plugin
```
