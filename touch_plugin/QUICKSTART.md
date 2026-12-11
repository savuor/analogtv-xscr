# Blue Rectangle TOP Plugin - Project Summary

## What Was Created

A complete TouchDesigner C++ plugin (TOP - Texture Operator) that processes RGB images and draws an animated blue rectangle on top of them.

## Project Files

```
touch_plugin/
├── CMakeLists.txt              # CMake build configuration
├── BlueRectTOP.h               # Plugin class header
├── BlueRectTOP.cpp             # Plugin implementation
├── README.md                   # Feature documentation
├── BUILD.md                    # Build instructions
├── TECHNICAL.md                # Technical deep dive
└── QUICKSTART.md              # This file
```

## Key Features

✅ **Input Processing**
- Accepts RGB/RGBA images as input
- Supports both 8-bit and 32-bit float pixel formats
- Automatic format conversion

✅ **Drawing Capability**
- Draws a 32×32 pixel blue rectangle
- Pure blue color (R=0, G=0, B=1, A=1)
- Positioned at the top of the image

✅ **Animation**
- Rectangle moves horizontally from left to right
- Smooth motion across the full image width
- Cycles every 5 seconds (then jumps back to start)
- Runs continuously

✅ **Information Output**
- Provides frame count via Info CHOP
- Provides elapsed time via Info CHOP
- Useful for debugging and monitoring

## Architecture Overview

```
┌─────────────────────────────────────────┐
│   Input Image (RGB/RGBA)                │
│   • From any TOP operator               │
│   • Any resolution                      │
│   • RGBA8 or RGBA32Float format        │
└──────────────┬──────────────────────────┘
               │
               ▼
┌─────────────────────────────────────────┐
│   BlueRectTOP Plugin                    │
│   1. Download texture from input        │
│   2. Convert format if needed           │
│   3. Calculate rectangle position       │
│      rectX = (time % 5) / 5 * width    │
│   4. Draw blue rectangle                │
│   5. Upload result to output            │
└──────────────┬──────────────────────────┘
               │
               ▼
┌─────────────────────────────────────────┐
│   Output Image (RGBA32Float)            │
│   • With blue rectangle overlay         │
│   • Ready for further processing        │
│   • Connected to next TOP operators     │
└─────────────────────────────────────────┘
```

## Animation Timeline

```
Time:    0s        1.25s       2.5s        3.75s       5s (repeat)
Pos:     [█ ]      .   [█ ]    .....  [█ ]   .....  [█ ]
         └─────────────────────────────────────────┘
         Rectangle moving left to right, then reset
```

Where `█` represents the 32×32 blue rectangle.

## Quick Start

### For Building:

```bash
# 1. Navigate to the folder
cd C:\Users\savuo\Documents\code\analogtv-xscr\touch_plugin

# 2. Create build directory
mkdir build
cd build

# 3. Configure
cmake .. -G "Visual Studio 17 2022"

# 4. Build
cmake --build . --config Release

# 5. Find compiled DLL at: build/bin/BlueRectTOP.dll
```

### For Using:

```
1. Copy BlueRectTOP.dll to TouchDesigner Plugins folder
   C:\Users\<YourUsername>\AppData\Roaming\Derivative\TouchDesigner\Plugins

2. Restart TouchDesigner

3. Create a new TOP
   Search for: "Bluerect" or "Blue Rectangle"

4. Connect an image input

5. Watch the blue rectangle animate!
```

## Code Highlights

### Main Processing Loop

```cpp
// Calculate rectangle position (moves right, cycles every 5 seconds)
double cycleProgress = fmod(myTotalTime, 5.0);  // 0 to 5 seconds
int rectX = (int)(cycleProgress / 5.0 * (width - 32));

// Draw on every pixel
for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
        // Check if inside rectangle
        if (x >= rectX && x < rectX + 32 &&
            y >= 0 && y < 32) {
            // Draw blue
            pixels[idx + 0] = 0.0f;  // R
            pixels[idx + 1] = 0.0f;  // G
            pixels[idx + 2] = 1.0f;  // B
            pixels[idx + 3] = 1.0f;  // A
        }
    }
}
```

### Plugin Registration

```cpp
// Called by TouchDesigner to get plugin info
void FillTOPPluginInfo(TOP_PluginInfo *info) {
    info->customOPInfo.opType->setString("Bluerect");
    info->customOPInfo.opLabel->setString("Blue Rectangle");
    info->customOPInfo.minInputs = 1;
    info->customOPInfo.maxInputs = 1;
}
```

## Customization Ideas

Easy modifications you can make:

| Feature | How to Change | Location |
|---------|---------------|----------|
| Rectangle size | Change `rectWidth` and `rectHeight` | BlueRectTOP.cpp line ~105 |
| Rectangle color | Modify RGBA values in drawing loop | BlueRectTOP.cpp line ~135-140 |
| Cycle time | Change `cycleTime = 5` value | BlueRectTOP.cpp line ~105 |
| Starting position | Modify `rectX` calculation | BlueRectTOP.cpp line ~108 |
| Vertical position | Change `rectY` value or make it animate | BlueRectTOP.cpp line ~109 |
| Multiple rectangles | Add loop over different positions/colors | BlueRectTOP.cpp line ~125+ |

## Technical Stack

- **Language**: C++11
- **Framework**: TouchDesigner C++ TOP API
- **Build System**: CMake 3.24+
- **Compiler**: MSVC 2019+ (Visual Studio)
- **Platform**: Windows 64-bit

## Implementation Approach

The plugin uses a **CPU-based approach**:
- ✅ Pros: Simple to understand, works on all hardware
- ⚠️ Cons: Slower than GPU for high resolutions

For better performance with 4K images, consider GPU acceleration using:
- CUDA (NVIDIA GPUs)
- OpenGL compute shaders
- DirectX compute shaders

(Examples available in TouchDesigner samples)

## Troubleshooting Quick Reference

| Problem | Solution |
|---------|----------|
| "Header not found" error | Copy SDK headers or update CMakeLists.txt include paths |
| DLL doesn't load | Check Plugins folder path, restart TouchDesigner |
| Black output | Verify pixel format conversion code |
| Rectangle not visible | Check RGBA color values and bounds checking |
| Animation stutters | Frame time calculation may need adjustment |

See BUILD.md and TECHNICAL.md for detailed troubleshooting.

## Example Usage in TouchDesigner Network

```
[Video File IN] 
    ↓
[Composite TOP]
    ↓
[Blue Rectangle TOP] ← This plugin
    ↓
[Render TOP / Out TOP]
```

## Learning Resources

This plugin demonstrates:
- ✓ Creating TouchDesigner C++ plugins
- ✓ Reading texture input data
- ✓ Processing pixel data on CPU
- ✓ Writing texture output data
- ✓ Time-based animation
- ✓ Format conversion
- ✓ CMake build configuration
- ✓ Memory management with smart pointers

Great for learning TouchDesigner plugin development!

## Next Steps

1. **Build the plugin** (see BUILD.md)
2. **Install in TouchDesigner** (see README.md)
3. **Test with an image input** (create a test network)
4. **Customize the behavior** (modify code, rebuild)
5. **Explore advanced features** (see TECHNICAL.md)

## Support

For TouchDesigner C++ development questions:
- TouchDesigner Official Documentation
- CustomOperatorSamples repository
- TouchDesigner Forums and Discord

For plugin-specific issues:
- Check error messages in TouchDesigner console
- Review TECHNICAL.md debugging section
- Examine the CPUMemoryTOP example for reference

---

**Status**: ✅ Ready to build and use!

**Last Updated**: 2026-12-11
