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
  - Pulse `Switch` shows a 0.1 s white flash, then toggles the active channel.
- Input menu values are `"0"` to `"3"` (default 0 and 1).
- `Yheight` (0 to 1, clamped) sets the rectangle's Y position.
- `Rotation` (0 to 1 maps to 0 to 360 degrees, not clamped) rotates the 32x32 blue rectangle.
- The rectangle moves horizontally: `x = fmod(time, 5) / 5 * (width - 32)`.
- Time advances by a fixed 1/60 per execute, not by real frame time.
- Info CHOP channels: `executeCount`, `totalTime`.

## Build

Requirements: CMake 3.24+, Visual Studio 2022 with the C++ workload, TouchDesigner installed.

Run `build.bat`. It:

1. Checks for CMake and for TouchDesigner at `TD_INSTALLATION_PATH` (default `C:\Program Files\Derivative\TouchDesigner`).
2. Configures with `Visual Studio 17 2022` and builds `Release`.
3. Copies `build\Release\BlueRectTOP.dll` to `%USERPROFILE%\Documents\Derivative\Plugins`.

Manual build: `cmake -S . -B build -G "Visual Studio 17 2022" -DTD_INSTALLATION_PATH="..."`, then `cmake --build build --config Release`.

Restart TouchDesigner after installing.

## Parameter naming rule

TouchDesigner rejects parameter names at plugin load unless they start with an uppercase letter followed only by lowercase letters and digits. For example, `Ch2input1` is valid and `Ch2Input1` is not. Keep this in mind when adding parameters.
