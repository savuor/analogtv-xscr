# Blue Rectangle TOP Plugin - Visual Documentation

## Plugin Data Flow Diagram

```
╔════════════════════════════════════════════════════════════════════╗
║                     TouchDesigner Environment                      ║
║                                                                    ║
║  ┌──────────────┐      ┌──────────────┐      ┌──────────────┐    ║
║  │   Input      │      │  Blue Rect   │      │   Output     │    ║
║  │    TOP       │─────▶│     TOP      │─────▶│    TOP       │    ║
║  │  (Image)     │      │  (Plugin)    │      │  (Result)    │    ║
║  └──────────────┘      └──────────────┘      └──────────────┘    ║
║                               │                                    ║
║                               │                                    ║
║                        ┌──────▼──────┐                            ║
║                        │  Info CHOP   │                            ║
║                        │  (Optional)  │                            ║
║                        └──────────────┘                            ║
║                                                                    ║
╚════════════════════════════════════════════════════════════════════╝
```

## Plugin Internal Processing

```
Input Texture Data
       │
       ▼
┌─────────────────────────────────┐
│  1. Download from Input TOP     │
│     • Get texture pointer       │
│     • Get width, height         │
│     • Get pixel format          │
└─────────────────────────────────┘
       │
       ▼
┌─────────────────────────────────┐
│  2. Format Conversion           │
│     • RGBA8 → RGBA32Float?      │
│     • Already float?            │
│     • Direct copy or convert    │
└─────────────────────────────────┘
       │
       ▼
┌─────────────────────────────────┐
│  3. Create Output Buffer        │
│     • Allocate memory           │
│     • width × height × 4 × 4B   │
└─────────────────────────────────┘
       │
       ▼
┌─────────────────────────────────┐
│  4. Calculate Rectangle Pos     │
│     • Current time (myTotalTime)│
│     • Position = (time%5)/5     │
│       × (width - rectWidth)     │
└─────────────────────────────────┘
       │
       ▼
┌─────────────────────────────────┐
│  5. Loop Through All Pixels     │
│     for y = 0 to height         │
│       for x = 0 to width        │
│         if inside rectangle     │
│           draw BLUE             │
│         else                    │
│           copy from input       │
└─────────────────────────────────┘
       │
       ▼
┌─────────────────────────────────┐
│  6. Upload Output Texture       │
│     • Pass buffer to TouchDes.  │
│     • Specify format            │
│     • Register with display     │
└─────────────────────────────────┘
       │
       ▼
   Output Ready
```

## Animation Timeline

```
Time (seconds):  0    1    2    3    4    5    6    7    8    9   10
                 │    │    │    │    │    │    │    │    │    │    │
Rectangle Pos:  [█───────────────────────────────────]
                 Left                              Right
                 
                [█───────────────────────────────────]  (Reset to Left)
                
                 Cycle = 5 seconds
                 ◄──────────────────►

Position Formula:
  cycleProgress = time % 5.0  (0.0 to 5.0)
  rectX = (cycleProgress / 5.0) * (imageWidth - 32)
```

## Pixel Coordinate System

```
Example: 320×240 image, 32×32 rectangle at different times

t=0s (start):
┌──────────────────────────────────┐
│█████████████████████████████████ │
│█████████████████████████████████ │
│█████████████████████████████████ │
│█████████████████████████████████ │
│..............................████ │
│      Rest of image (unchanged)   │
└──────────────────────────────────┘
  x=0

t=2.5s (middle):
┌──────────────────────────────────┐
│.......█████████████████████████. │
│.......█████████████████████████. │
│.......█████████████████████████. │
│.......█████████████████████████. │
│.............................████ │
│      Rest of image (unchanged)   │
└──────────────────────────────────┘
  x=144 (approximate)

t=5s (end, then reset):
┌──────────────────────────────────┐
│.............................█████│
│.............................█████│
│.............................█████│
│.............................█████│
│.......................████████████│
│      Rest of image (unchanged)   │
└──────────────────────────────────┘
  x=288

Then immediately back to t=0s and repeats...
```

## Class Architecture

```
╔════════════════════════════════════════╗
║  TOP_CPlusPlusBase                     ║
║  (from TouchDesigner SDK)              ║
║                                        ║
║  Abstract base class for all TOP       ║
║  plugins. Defines the interface.       ║
╚════════════════════════════════════════╝
              ▲
              │ inherits from
              │
╔════════════════════════════════════════╗
║  BlueRectTOP                           ║
║                                        ║
║  Members:                              ║
║  • myNodeInfo                          ║
║  • myContext                           ║
║  • myExecuteCount                      ║
║  • myTotalTime                         ║
║                                        ║
║  Methods:                              ║
║  • execute()                           ║
║  • getGeneralInfo()                    ║
║  • getInfoCHOPChan()                   ║
║  • setupParameters()                   ║
║  • (+ inherited virtual methods)       ║
╚════════════════════════════════════════╝
```

## Memory Layout (RGBA32Float)

```
Pixel data layout in memory (32 bytes per 2 pixels):

┌────────────────────────────────────────────────┐
│ Pixel 0: RGBA32Float (16 bytes)               │
├────────────────────────────────────────────────┤
│  Offset  │ Size │ Component │ Value           │
│    0     │  4B  │ R (Red)   │ float 0.0-1.0   │
│    4     │  4B  │ G (Green) │ float 0.0-1.0   │
│    8     │  4B  │ B (Blue)  │ float 0.0-1.0   │
│   12     │  4B  │ A (Alpha) │ float 0.0-1.0   │
├────────────────────────────────────────────────┤
│ Pixel 1: RGBA32Float (16 bytes)               │
├────────────────────────────────────────────────┤
│    16    │  4B  │ R         │ float 0.0-1.0   │
│    20    │  4B  │ G         │ float 0.0-1.0   │
│    24    │  4B  │ B         │ float 0.0-1.0   │
│    28    │  4B  │ A         │ float 0.0-1.0   │
├────────────────────────────────────────────────┤
│ ... continues for all pixels ...              │
└────────────────────────────────────────────────┘

Blue Rectangle Pixel Values:
  R = 0.0  (no red)
  G = 0.0  (no green)
  B = 1.0  (full blue)
  A = 1.0  (fully opaque)
```

## Rectangle Region Example

```
Image dimensions: 640 × 480
Rectangle size: 32 × 32
Time: 2.5 seconds (middle of 5-second cycle)

cycleProgress = 2.5 % 5.0 = 2.5
rectX = (2.5 / 5.0) * (640 - 32) = 0.5 * 608 = 304

Bounding box of rectangle:
  Top-left:     (304, 0)
  Bottom-right: (336, 32)  (304+32=336, 0+32=32)
  Width:  32 pixels
  Height: 32 pixels

Pixel (x,y) is inside rectangle if:
  x >= 304 AND x < 336 AND y >= 0 AND y < 32
```

## Execution Flow

```
TouchDesigner Frame
       │
       ▼
┌──────────────────────────────────┐
│ execute() called                 │
│ (once per frame)                 │
└──────────────────────────────────┘
       │
       ├─► myExecuteCount++
       │
       ├─► Get input TOP
       │
       ├─► Download texture data
       │
       ├─► myTotalTime += frameTime
       │
       ├─► Calculate rectX
       │
       ├─► Loop all pixels:
       │   ├─ If inside rect: color = BLUE
       │   └─ Else: color = input color
       │
       ├─► Upload buffer
       │
       └─► return
       
       ▼
Output ready for next TOP in network
```

## Color Representation

```
RGB Color Channels (0.0 = none, 1.0 = full):

BLUE:        PURE BLUE:     CYAN:          MAGENTA:
R=0.0        R=0.0          R=0.0          R=1.0
G=0.0        G=0.0          G=1.0          G=0.0
B=1.0        B=1.0          B=1.0          B=1.0
(output)     (our plugin)    (bonus info)   (bonus info)

WHITE:       BLACK:         RED:           GREEN:
R=1.0        R=0.0          R=1.0          R=0.0
G=1.0        G=0.0          G=0.0          G=1.0
B=1.0        B=0.0          B=0.0          B=0.0
```

## Plugin Lifecycle

```
1. Initialization (once)
   └─► Constructor called by TouchDesigner
       └─► myExecuteCount = 0
       └─► myTotalTime = 0.0

2. Configuration (once)
   └─► getGeneralInfo() called
   └─► setupParameters() called

3. Execution Loop (every frame)
   └─► execute() called
       └─► Process texture
       └─► Update myTotalTime
       └─► Output result
       └─► Repeat each frame

4. Info Output (optional)
   └─► getInfoCHOPChan() called when Info CHOP connected
       └─► Provides executeCount
       └─► Provides totalTime

5. Cleanup (on exit)
   └─► Destructor called
   └─► Resources freed
```

## Performance Characteristics

```
Input (640×480):
  • Pixels to process: 307,200
  • Bytes per pixel: 16 (RGBA32Float)
  • Total memory: ~4.9 MB
  • Copy time: ~1-2 ms (modern CPU)
  • Rectangle drawing: ~0.1 ms (only 1024 pixels)
  • Total per frame @ 60fps: ~2-3 ms

Input (1920×1080):
  • Pixels to process: 2,073,600
  • Bytes per pixel: 16
  • Total memory: ~33 MB
  • Copy time: ~5-10 ms
  • Rectangle drawing: ~0.1 ms
  • Total per frame @ 60fps: ~5-10 ms

Input (3840×2160):
  • Pixels to process: 8,294,400
  • Bytes per pixel: 16
  • Total memory: ~133 MB
  • Copy time: ~20-40 ms
  • Rectangle drawing: ~0.1 ms
  • Total per frame @ 60fps: ~20-40 ms (might drop frames!)

For 4K, consider GPU-accelerated version using CUDA or OpenGL
```

---

These diagrams and visualizations help understand:
- How the plugin processes data
- The timing and animation logic
- The pixel layout and colors
- The overall architecture
- Performance characteristics
