# Blue Rectangle TOP Plugin - Usage Guide

## ✅ Build Status
The plugin has been successfully built and is ready to use!

**Build Output:**
- DLL: `C:\Users\savuo\Documents\code\analogtv-xscr\touch_plugin\build\Release\BlueRectTOP.dll`
- Installed to: `%APPDATA%\Derivative\TouchDesigner\Plugins\BlueRectTOP.dll`

## Installation

### Option 1: Automatic Installation (Recommended)
Run the build script - it automatically installs the plugin:
```bash
cd C:\Users\savuo\Documents\code\analogtv-xscr\touch_plugin
.\build.bat
```

The script will:
1. Compile the C++ plugin
2. Create the plugins directory if needed
3. Copy the DLL to `%APPDATA%\Derivative\TouchDesigner\Plugins`

### Option 2: Manual Installation
If you've already built the plugin or want to reinstall:
1. Copy `build\Release\BlueRectTOP.dll`
2. Navigate to: `%APPDATA%\Derivative\TouchDesigner\Plugins`
3. Paste the DLL there
4. Restart TouchDesigner

## Using the Plugin in TouchDesigner

### Step 1: Restart TouchDesigner
If TouchDesigner is running, restart it so it loads the new plugin.

### Step 2: Create the OP
1. In TouchDesigner, right-click in the network
2. Select **Operators > TOP** (or type `TOP`)
3. Search for **"Bluerect"** in the operator picker
4. Click to create it

### Step 3: Wire Your Texture
1. Create or load an RGB texture as input (e.g., Movie File TOP, Image TOP)
2. Connect its output to the **BlueRectTOP** input
3. The output will show your image with an animated blue rectangle on top

## Plugin Behavior

### Animation Details
- **Rectangle Size:** 32×32 pixels
- **Animation Cycle:** 5 seconds
- **Movement:** Horizontal (left to right)
- **Repeat:** Returns to left after reaching right edge

### Input/Output
- **Input:** RGB texture (any resolution)
- **Output:** RGB texture with blue rectangle overlay
- **Rectangle Color:** Pure blue (R=0, G=0, B=255)

## Troubleshooting

### Plugin doesn't appear in operator picker
1. **Check installation path:**
   ```
   %APPDATA%\Derivative\TouchDesigner\Plugins
   ```
   On Windows: `C:\Users\<YourUsername>\AppData\Roaming\Derivative\TouchDesigner\Plugins`

2. **Verify DLL is there:**
   - Open Windows Explorer
   - Paste the path above into the address bar
   - Look for `BlueRectTOP.dll`

3. **Restart TouchDesigner:**
   - TouchDesigner only loads plugins on startup
   - If you just copied the DLL, restart the application

### "Cannot load plugin" error
1. Verify you built for **Release** configuration
2. Check that your TouchDesigner is 64-bit
3. Ensure the DLL is in the correct plugins folder
4. Try rebuilding: `.\build.bat`

### Rectangle doesn't appear or animation doesn't work
1. Verify input is connected to the OP
2. Check that input is a valid RGB texture
3. Try with a simple Movie File TOP as input
4. Check the console output in TouchDesigner for errors

## Rebuilding After Changes

If you modify the C++ source code:

```bash
cd C:\Users\savuo\Documents\code\analogtv-xscr\touch_plugin
.\build.bat
# DLL is automatically installed to plugins folder
# Restart TouchDesigner to load changes
```

## Technical Details

### Source Files
- **BlueRectTOP.h** - Plugin class definition
- **BlueRectTOP.cpp** - Main plugin implementation with animation logic
- **CMakeLists.txt** - Build configuration
- **build.bat** - Build automation script

### SDK Files (Do not edit)
- **TOP_CPlusPlusBase.h** - TouchDesigner plugin base class
- **CPlusPlus_Common.h** - Common TouchDesigner types
- **BitMaskFlags.h** - Bit flag utilities

### Build System
- **CMake** - Cross-platform build configuration
- **Visual Studio 2022** - C++ compiler
- **Windows SDK 10.0** - Target Windows platform

## Animation Algorithm

The rectangle position is calculated as:
```cpp
double cycleTime = 5.0;  // 5-second cycle
double cycleProgress = fmod(currentTime, cycleTime);
int rectX = (int)(cycleProgress / cycleTime * (width - rectWidth));
```

This creates smooth linear movement from left to right, completing one cycle every 5 seconds.

## Next Steps

1. ✅ Plugin built and installed
2. ⏱️ Restart TouchDesigner to load it
3. 🎨 Create a TOP operator named "bluerect"
4. 🔗 Wire in a texture
5. 🎬 Watch the animated blue rectangle!

## Support

If you need to modify the plugin:
- Edit `BlueRectTOP.cpp` and `BlueRectTOP.h`
- Run `.\build.bat` to rebuild
- Restart TouchDesigner to reload
- The changes will appear in the operator

For more information about TouchDesigner custom operators, see the official documentation:
- https://docs.derivative.ca/Custom_Operator_SDKs
- https://github.com/TouchDesigner/CustomOperatorSamples
