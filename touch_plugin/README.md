# Blue Rectangle TOP Plugin for TouchDesigner

A custom TouchDesigner TOP (Texture Operator) that draws a moving blue rectangle on top of an RGB input texture.

## Features

- **Input**: Accepts an RGB/RGBA image as input
- **Output**: Outputs the same image with a 32x32 blue rectangle drawn on top
- **Animation**: The rectangle moves horizontally from left to right, completing one cycle every 5 seconds
- **Format Support**: Handles both RGBA8 (8-bit) and RGBA32Float formats

## Plugin Behavior

- Rectangle size: 32x32 pixels
- Rectangle color: Pure blue (R=0, G=0, B=1)
- Rectangle position: Moves horizontally across the image
- Cycle time: 5 seconds (after 5 seconds, jumps back to the left)
- Starting position: Left side of the image (x=0)

## Building

### Prerequisites

- Visual Studio 2019 or later (with C++ workload)
- CMake 3.24 or later
- TouchDesigner 2025.30000 or later SDK installed

### Build Steps

1. Create a build directory:
```bash
mkdir build
cd build
```

2. Configure CMake:
```bash
cmake .. -G "Visual Studio 16 2019"
```

3. Build the plugin:
```bash
cmake --build . --config Release
```

4. The compiled DLL will be in `build/bin/BlueRectTOP.dll`

## Installation

1. Build the plugin (see above)
2. Copy `BlueRectTOP.dll` to your TouchDesigner Plugins directory:
   - Windows: `%APPDATA%\Derivative\TouchDesigner\Plugins`
3. Restart TouchDesigner
4. Create a new TOP operator and search for "Blue Rectangle"

## Usage in TouchDesigner

1. Connect an image source to the input of the Blue Rectangle TOP
2. The operator will process the input and draw a moving blue rectangle on top
3. Connect the output to a Composite TOP or other visualization
4. The rectangle will animate continuously, moving right and jumping back every 5 seconds

## Info CHOP Output

The operator provides information via Info CHOP:
- `executeCount`: Number of times the execute function has been called
- `totalTime`: Total elapsed time in seconds

## Implementation Details

The plugin:
1. Reads the input texture from the connected TOP
2. Converts the texture data to RGBA32Float format if needed
3. Copies the input data to the output buffer
4. Calculates the rectangle position based on elapsed time
5. Overwrites pixels inside the rectangle region with blue color
6. Uploads the modified texture to the output

## Code Structure

- `BlueRectTOP.h`: Class definition
- `BlueRectTOP.cpp`: Implementation with:
  - `FillTOPPluginInfo()`: Plugin metadata and initialization
  - `CreateTOPInstance()`: Factory function to create plugin instances
  - `BlueRectTOP::execute()`: Main processing function
  - Utility functions for Info CHOP output

## Customization

To modify the plugin behavior:

1. **Rectangle size**: Change `rectWidth` and `rectHeight` in `execute()`
2. **Rectangle color**: Modify the RGBA values in the drawing loop
3. **Cycle time**: Change `cycleTime` value (currently 5 seconds)
4. **Rectangle position**: Modify the `rectX` and `rectY` calculations
5. **Input format support**: Add more format conversions in the data processing section

## License

This plugin follows the same license as TouchDesigner custom operator samples.

## References

- [TouchDesigner Custom Operator Samples](https://github.com/TouchDesigner/CustomOperatorSamples)
- TouchDesigner C++ Plugin SDK Documentation
