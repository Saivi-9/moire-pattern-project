# Moiré Lab – Pattern Interference & Aliasing Visualiser

An interactive C++17 computer graphics application built with the **Gorgon 4.2** SDK. It follows the standard `Examples/Computer Science/1-ComputerGraphics` template structure so `Source/Application.h` and `Source/Application.cpp` can be submitted directly.

## Build & Run (Windows)

The Gorgon SDK is expected at `C:/Program Files (x86)/Gorgon` (already installed).

```powershell
cmake --preset WindowsVS2026
cmake --build build --config Release
.\Bin\MoireLab.exe
```

To build Debug instead (outputs `Bin/MoireLab_d.exe` so it won't overwrite the faster Release `Bin/MoireLab.exe`):

```powershell
cmake --build build --config Debug
```

*(Because `WindowsVS2026` uses the `Visual Studio 18 2026` generator, these commands work from any standard PowerShell/CMD terminal or VS Code without running `vcvars64.bat`.)*

## Implemented Concepts

- **Geometric Primitives**: Parallel lines, square grids, and concentric circles evaluated analytically in continuous world space (`[-300, +300]`).
- **2D Affine Transformations**: Inverse transform mapping world coordinates into pattern-local coordinates (`translation`, `rotation`, and `scaling`).
- **Pattern Interference (Moiré)**: Optical Multiply (double-ink intersections), Distinct Colors (Base/Overlay/Overlap), and Difference (XOR) blend modes.
- **Digital Sampling & Aliasing**: Switch rendering resolution between `600x600`, `400x400`, `300x300`, `200x200`, `150x150`, and `100x100` over the same continuous world span, with nearest-neighbor display scaling and a pixel grid overlay when zoomed in.
- **Anti-Aliasing**: Compare **1× Center-Point Sampling** against **4×4 Supersampled Anti-Aliasing (SSAA)** side by side in **Split Comparison** mode (red vertical divider at `x = res / 2`).
- **Live Metrics**: Displays active resolution, world units per pixel, Nyquist minimum period (`2 * step`), `[ALIASING!]` warning, and theoretical Moiré beat wavelength for linear/grid pairs.

## Curated Demo Presets

1. **Small-Angle Line Moire** – Identical parallel lines rotated by `5°`
2. **Frequency-Beat Grid Moire** – Aligned square grids with slightly different spacing (`12.0` vs `13.2`)
3. **Rotated Grid (Color Layers)** – Color-coded base and overlay grids rotated by `7.5°` with 4×4 SSAA
4. **Concentric Rings Moire** – Offset concentric circles (`36` units) producing hyperbolic interference fringes
5. **Aliasing vs SSAA Split** – Fine lines at `200x200` showing 1× point sampling (left) vs 4×4 SSAA (right)
6. **Nyquist Violation (Low Res)** – Fine square grid sampled at `100x100` in split comparison mode
7. **Animated Moire Sweep** – Live rotating color-coded grids at `400x400` demonstrating evolving interference fringes

## Interactive Controls

- **Animation (`Play`/`Pause`)**: Uses Gorgon's `BeforeFrameEvent` + `Time::DeltaTime()` loop with three modes: **Rotate Overlay**, **Translate Drift**, and **Scale Pulse**, plus adjustable **Speed**.
- **Mouse Drag on Canvas**: Translates the overlay pattern live in world space when overlay is enabled.
- **`-1 deg` / `+1 deg`**: Quick rotation steps for the overlay pattern.
- **`Reset`**: Pauses animation and resets overlay offset to `(0, 0)` and zoom to `1x`.
- **`Save`**: Exports the crisp displayed image (`displayBitmap`) to PNG for report screenshots.

## Lecturer Submission Files

Only these two source files contain the application implementation:

- `Source/Application.h`
- `Source/Application.cpp`
