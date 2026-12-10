# VOIDPULSE // OLED-01

An original retro-3D monochrome OLED handheld arcade game built from scratch in **C11** and **C++14** with zero external third-party game frameworks.

## Architecture (C11 + C++14 Hybrid)
- **Pure C11 Core (`src/core/`)**
  - `vp_math.c/.h`: 3D vector/Euler math, perspective projection, near-plane 3D segment clipping, deterministic xorshift32 PRNG.
  - `vp_oled.c/.h`: `256x144` software OLED framebuffer with phosphor persistence decay, Bresenham line rasterizer, 3D wireframe primitives (gridded monoliths, octahedrons, tunnel ring gates), and custom 5x7 bitmap font.
  - `vp_audio.c/.h`: Real-time multi-voice procedural PCM synthesizer & chiptune/ambient sequencer via WinMM (`waveOutOpen`).
  - `vp_save.c/.h`: Binary save file (`voidpulse_save.dat`) protected by CRC32 checksum verification, storing top-5 leaderboard entries and lifetime statistics.
- **Modern C++14 Gameplay (`src/game/`)**
  - `vp_sprites.hpp`: Hand-crafted pixel sprite matrices (banking player starfighter, pixel hearts, enemies, explosions).
  - `vp_entities.hpp` & `vp_engine.cpp`: Wave director, 3 game modes (`ARCADE RUN`, `ENDLESS OVERDRIVE`, `ZEN BRAIN-CLEAR`), 4 active enemy classes, 3D obstacle monoliths & fly-through tunnel gates, 3 multi-phase 3D wireframe bosses, combo multiplier (`x1..x8`), phase-dash afterimages, and Overdrive hyper-beam.
- **Win32 Virtual Hardware Shell (`src/platform/`)**
  - `vp_console_shell.cpp/.hpp`: Translucent smoky-acrylic handheld console chassis with reactive side RGB LED light diffusion, animated mechanical keycaps, clickable pill side buttons, and toggleable **OLED Cinema Mode**.
  - `vp_main_win32.cpp`: High-precision `60 Hz` fixed-timestep Win32 loop using `StretchDIBits`.

## Controls
- **Move / Steer**: `WASD` or `Arrow Keys`
- **Fire / Confirm**: `Space`, `Z`, `J`, or click right console keycap
- **Phase-Dash (i-frames)**: `Shift`, `X`, or `K`
- **Overdrive Beam (when >= 50% energy)**: `E`, `C`, or `L`
- **Cycle OLED Theme**: `T` or click left white pill button
- **Toggle Console / Cinema View**: `V` or click right white pill button
- **Mute Audio**: `M`
- **Pause / Back**: `P` or `Esc`
- **Fullscreen**: `F11`

## Build & Run (MinGW-w64 / MinGW GCC)
```bat
build.bat
build\VoidPulseOLED.exe
```
Or using `mingw32-make`:
```bat
mingw32-make
mingw32-make test
```
