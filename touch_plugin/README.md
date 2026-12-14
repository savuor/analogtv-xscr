# Analog TV TOP (TouchDesigner C++ plugin)

A CPU TOP that runs the analog TV engine from `src/` (the same `analogtv_core` library used by the CLI and GUI) on TouchDesigner inputs.

## Behaviour

- Operator type `Analogtv` (label "Analog TV"). Execute mode `CPUMem`.
- Output size comes from the node's suggested output (Resolution); falls back to 512x512. When the size changes, the TV object is rebuilt.
- Two channels. The displayed channel is `myActiveChannel`.
  - Channel 0 uses inputs 0 and 1. Channel 1 uses inputs 2 and 3.
  - A connected input adds a reception to its channel. An unconnected input adds none.
  - A channel with no connected inputs gets one placeholder reception with an empty image.
- Pulse `Switch` toggles the active channel. It is a one-frame event, and the TV's channel-change transition runs from there.
- Pulse `Turnon` restarts the turn-on effect. Its time is counted in state frames (`kStateFps` = 60), not timeline time, so it does not follow rewinds.
- Common settings are on the `TV` page: tint, color, brightness, contrast, TV width and height, squish, bottom squeeze, shrink probability, flutter, horizontal desync, channel change cycles.
- Per-channel noise: `Ch0noise` and `Ch1noise`, also on the `TV` page.
- Per-input pages `Input 0/0`, `Input 0/1`, `Input 1/0`, `Input 1/1` (channel/reception): level, multipath, offset, frequency error, hfloss, and the `ImageSource` settings (SSAVI, color burst, filter, vertical smoothing, timestamp, underscan, line overscan). Parameter names are `Input{N}level`, `Input{N}ofs`, and so on, where N is the input index.
- Offset (`Input{N}ofs`) is applied only when its value changes. The engine adds `freqerr` to `ofs` every frame, so applying the parameter every frame would cancel that drift.
- The output is forced to opaque (alpha 255). The engine writes alpha 0, and the CLI and GUI ignore it.
- Orientation: the input is downloaded with `verticalFlip` and the output is uploaded with `TOP_FirstPixel::TopLeft`, so no `flip()` is needed.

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
