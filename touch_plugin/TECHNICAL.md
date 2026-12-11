# Technical Documentation - Blue Rectangle TOP Plugin

## Overview

This is a TouchDesigner C++ TOP (Texture Operator) that demonstrates:
- Reading input texture data from another TOP
- Processing pixel data in CPU memory
- Writing output texture data
- Time-based animation
- Format conversion between pixel formats

## Architecture

### Class Hierarchy

```
TOP_CPlusPlusBase (from TouchDesigner SDK)
    └── BlueRectTOP (our plugin)
```

### Key Methods

#### `FillTOPPluginInfo(TOP_PluginInfo *info)`
Provides metadata about the plugin to TouchDesigner:
- Op type: "Bluerect" (must be unique, start with capital letter)
- Op label: "Blue Rectangle" (friendly name)
- Op icon: "BLR" (3-letter code)
- Input requirements: Requires 1 input
- Execute mode: `CPUMem` (CPU-based processing)

#### `CreateTOPInstance(const OP_NodeInfo* info, TOP_Context* context)`
Factory function called by TouchDesigner to create plugin instances. Returns a new `BlueRectTOP` object.

#### `BlueRectTOP::execute(TOP_Output* output, const OP_Inputs* inputs, void* reserved1)`
Main processing function called every frame:

1. **Input Retrieval**
   - Gets the connected input TOP via `inputs->getInputTOP(0)`
   - Downloads texture data using `downloadTexture()`
   - Waits for download to complete with `getData()`

2. **Texture Processing**
   - Converts input format to RGBA32Float if needed
   - Creates output buffer via `myContext->createOutputBuffer()`
   - Copies input data to output

3. **Rectangle Drawing**
   - Calculates rectangle position based on elapsed time:
     ```
     cycleProgress = time % 5.0  (0 to 5 seconds)
     rectX = (cycleProgress / 5.0) * (width - 32)
     ```
   - Overwrites pixels inside rectangle with blue (0, 0, 1, 1)

4. **Output Upload**
   - Creates `TOP_UploadInfo` with output texture specifications
   - Uploads buffer to TouchDesigner via `output->uploadBuffer()`

#### `getInfoCHOPChan()`
Provides diagnostic information accessible from an Info CHOP:
- `executeCount`: Frame counter
- `totalTime`: Accumulated time in seconds

### Data Flow

```
Input TOP
    ↓
downloadTexture() → OP_TOPDownloadResult
    ↓
getData() → float* (RGBA pixels)
    ↓
Create output buffer (uint64_t byteSize)
    ↓
Copy input + draw rectangle
    ↓
uploadBuffer()
    ↓
Output TOP
```

## Pixel Format Handling

The plugin handles multiple pixel formats:

### RGBA32Float
- 4 × 32-bit floats per pixel
- Range: 0.0 to 1.0
- Direct copy: `memcpy()`

### RGBA8Fixed
- 4 × 8-bit unsigned ints per pixel
- Range: 0 to 255
- Conversion: `value / 255.0f`

### Other Formats
- Falls back to direct memory copy
- May not produce correct results depending on format

## Animation Calculation

The rectangle position animates using modulo arithmetic:

```cpp
double cycleProgress = fmod(myTotalTime, cycleTime);  // 0 to 5 seconds
int rectX = (int)(cycleProgress / cycleTime * (width - rectWidth));
```

**Example with 1280-pixel wide image:**
- At t=0s: rectX = 0 (far left)
- At t=2.5s: rectX ≈ 624 (middle)
- At t=5s: rectX resets to 0 (far left)

## Memory Management

- **Input Buffer**: Downloaded via `downloadTexture()` 
  - Allocated by TouchDesigner
  - Automatically freed after `getData()` returns

- **Output Buffer**: Created via `myContext->createOutputBuffer()`
  - Size: `width * height * 4 * sizeof(float)` bytes
  - Automatically managed by TouchDesigner
  - Wrapped in `OP_SmartRef<TOP_Buffer>` (reference counted)

## Performance Considerations

1. **CPU-Based Processing**
   - Suitable for 1080p and smaller on modern CPUs
   - For 4K or real-time 60fps, consider GPU optimization

2. **Format Conversion Overhead**
   - RGBA8→RGBA32Float requires pixel-by-pixel conversion
   - Consider requesting native float input format in TouchDesigner

3. **Stall Points**
   - `downloadTexture()` → `getData()` causes main thread stall
   - For high-performance needs, use threading or GPU processing

## Extension Points

To extend this plugin:

### Add Adjustable Rectangle Size
In `setupParameters()`:
```cpp
void setupParameters(OP_ParameterManager *manager, void *reserved1)
{
    // Add custom parameters
    OP_NumericParameter p;
    p.name = "Width";
    p.defaultValues[0] = 32;
    manager->appendParameter(p);
}
```

Then read in `execute()`:
```cpp
int rectWidth = (int)inputs->getParDouble("Width");
```

### Change Rectangle Color
Modify the drawing loop to use adjustable parameters:
```cpp
float r = inputs->getParDouble("Red");
float g = inputs->getParDouble("Green");
float b = inputs->getParDouble("Blue");

outMem[idx + 0] = r;
outMem[idx + 1] = g;
outMem[idx + 2] = b;
```

### Add Multiple Rectangles
Loop over different positions with different colors:
```cpp
for (int rect = 0; rect < numRectangles; ++rect)
{
    // Calculate position for each rectangle
    // Draw with different colors
}
```

### GPU Acceleration (Advanced)
Replace CPU processing with:
- CUDA (CudaTOP example in TouchDesigner samples)
- OpenGL compute shaders
- DirectX compute shaders

## Compilation Details

### Compiler Requirements
- MSVC 2019 or later (Windows)
- C++11 or later
- 64-bit build only

### Preprocessor Definitions
None required for this basic implementation.

### Link Libraries
- None explicitly linked (depends on CMake configuration)
- TouchDesigner SDK provides core types

### Debug vs Release
- Release build recommended for production
- Debug build includes symbols for debugging

## Debugging

### Methods
1. **Info CHOP**: Check `executeCount` and `totalTime` values
2. **Console Output**: Add `printf()` for console messages
3. **Visual Studio Debugger**: 
   - Attach to TouchDesigner process
   - Set breakpoints in plugin code
   - Inspect variables at runtime

### Common Issues

| Issue | Cause | Solution |
|-------|-------|----------|
| Plugin doesn't load | Missing headers | Copy SDK headers or update include paths |
| Black output | Format conversion error | Check pixel format handling code |
| Stalled TouchDesigner | downloadTexture() wait | Move to separate thread (advanced) |
| Rectangle not visible | Color calculation error | Check RGBA value ranges (0.0-1.0) |
| Wrong animation speed | Frame rate assumption | Calculate real frame delta time |

## References

- TouchDesigner C++ Plugin SDK
- CustomOperatorSamples repository
- CPUMemoryTOP example (C:\Program Files\Derivative\TouchDesigner\Samples\CPlusPlus\CPUMemoryTOP)

## License

This plugin follows Derivative's Custom Operator Sample license terms.
