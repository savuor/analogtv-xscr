# Bluerect TOP (TouchDesigner C++ plugin)

A CPU TOP that blends up to 4 input TOPs per channel, then draws a moving blue rectangle on the result.

## Behaviour

- Operator type `Bluerect` (search for "Bluerect" in TouchDesigner). Execute mode `CPUMem`, 1 to 4 inputs.
- Output size comes from the node's suggested output (Resolution); falls back to 512x512.
- Each input is tiled (wrapped by modulo) across the output.
- Two channels. The displayed channel is `myActiveChannel`.
  - Channel 1 blends `Input1`/`Input2` with `Blend`.
  - Channel 2 blends `Ch2input1`/`Ch2input2` with `Ch2blend`.
  - Blend: `out = in1*(1-blend) + in2*blend`. Missing or unreadable inputs count as black.
  - Pulse `Switch` shows a white flash for 6 state frames (about 0.1 s at 60 fps), then toggles the active channel. The flash follows the state frame count, not the timeline.
- Pulse `Turnon` restarts a 5 s TV turn-on effect: brightness rises linearly from 0 to full, and a centred radial vignette shrinks to nothing. There is no effect after 5 s.
- Input menu values are `"0"` to `"3"` (default 0 and 1).
- `Yheight` (0 to 1, clamped) sets the rectangle's Y position.
- `Rotation` (0 to 1 maps to 0 to 360 degrees, not clamped) rotates the 32x32 blue rectangle.
- The blue rectangle moves horizontally on timeline time: `x = fmod(timelineTime, 5) / 5 * (width - 32)`, where `timelineTime = frame / rate` from `getTimeInfo()`. It pauses with the timeline and follows rewinds.
- A red 32x32 rectangle sits at 1/4 width, mid-height. It rotates by 3 degrees per execute call, so it follows the state frame count, which never goes back.
- Info CHOP channels: `executeCount` (state frame), `totalTime` (timeline seconds).

## Output buffer

A new `TOP_Buffer` is created with `createOutputBuffer` on every `execute`. The buffer is not kept between frames:

- `TOP_Output::uploadBuffer` takes ownership of the buffer and empties the `OP_SmartRef`, so the plugin cannot reuse it.
- Holding an extra reference would race with TouchDesigner, which may still read the uploaded buffer.
- The SDK samples (`CPUMemoryTOP.cpp`) follow the same pattern.

## Build

The plugin is built by the root [CMakeLists.txt](../CMakeLists.txt) as a subdirectory. It needs a TouchDesigner SDK. If `TD_INSTALLATION_PATH` has no SDK (for example, on Linux), the plugin is skipped and CMake logs it.

Cache variables:
- `TD_INSTALLATION_PATH`: TouchDesigner install directory (default `C:/Program Files/Derivative/TouchDesigner` on Windows).
- `TD_USER_PLUGIN_PATH`: where `cmake --install` copies the DLL (default `%USERPROFILE%/Documents/Derivative/Plugins` on Windows).

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
cmake --install build --config Release
```

Restart TouchDesigner after installing.

## Parameter naming rule

TouchDesigner rejects parameter names at plugin load unless they start with an uppercase letter followed only by lowercase letters and digits. For example, `Ch2input1` is valid and `Ch2Input1` is not. Keep this in mind when adding parameters.
