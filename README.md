# DRONE WARFARE — Battle for the Core

**DRONE WARFARE — Battle for the Core** is a futuristic 3D arcade drone combat game built from scratch in **C++17** and **OpenGL 3.3 Core Profile** using **FreeGLUT**, **GLEW**, **GLM**, and custom **GLSL** shaders. Every 3D drone model, arena structure, particle effect, UI widget, and synthesized sound effect is generated procedurally in code.

## Screenshots
| Main Menu (Live 3D Hangar) | Drone Hangar (3D Turntable) |
|---|---|
| ![Main Menu](docs/screenshots/menu.png) | ![Drone Hangar](docs/screenshots/hangar.png) |

| 4v4 Neon Foundry Combat (Third-Person) | First-Person Sensor Cockpit & Shields |
|---|---|
| ![Gameplay](docs/screenshots/gameplay.png) | ![First Person](docs/screenshots/firstperson.png) |

## Key Features
- **3 Procedural 3D Drone Classes**: `Phantom` (Scout: 80 HP / 40 SP / 18 m/s / 12 DMG), `Vanguard` (Balanced Assault: 100 HP / 60 SP / 13 m/s / 18 DMG), and `Titan` (Heavy: 150 HP / 100 SP / 9 m/s / 25 DMG) with distinct silhouettes, hierarchical rotor/core animations, and Blue/Red team materials.
- **Neon Foundry Arena (80m x 60m x 12m)**: Data-driven industrial arena featuring an animated central Energy Reactor, North/South elevated platforms, Energy Recharge Stations, tactical cover barriers, and atmospheric exponential fog.
- **Autonomous 4v4 Team Deathmatch**: 1 human pilot + 3 AI allies (`ECHO-01`, `NOVA-02`, `AXIS-03`) vs 4 AI opponents (`RAVEN-01`, `VIPER-02`, `SPECTRE-03`, `OMEGA-04`) driven by staggered finite state machines, 3D A* pathfinding, strict line-of-sight perception, and Easy/Normal/Hard difficulty profiles.
- **Modern OpenGL 3.3 Core Renderer**: Blinn-Phong + Fresnel metallic lighting, anti-aliased procedural grid/panel shaders, 2048x2048 PCF shadow mapping, RGBA16F HDR bloom post-processing, instanced billboard particles, and Low/Medium/High quality presets.
- **Procedural Audio Synthesizer**: Real-time `miniaudio` synth generating laser pulses, charged orbs, shield domes, explosions, thruster hum, and ambient synth music with automatic silent fallback.

## Dependencies & Toolchain
- **Compiler**: WinLibs MinGW-w64 GCC 16.2.0 (`x86_64-w64-mingw32`, UCRT, POSIX threads)
- **Build System**: CMake 3.20+ & Ninja
- **System SDKs**: FreeGLUT 3.8.0 (`C:\glut\freeglut-3.8.0`), GLEW 2.3.1 x64 (`C:\glew-2.3.1`)
- **Bundled Header-Only Libraries** (`third_party/`): GLM 1.0.1, nlohmann/json 3.11.3, `stb_truetype.h`, `stb_image_write.h`, `miniaudio.h` 0.11.21, Catch2 3.7.1.

## Build & Run Instructions (Windows x64)
```powershell
# 1. Verify toolchain
.\scripts\setup.ps1

# 2. Configure & build Release
.\scripts\build.ps1 -Config Release

# 3. Run automated Catch2 unit & integration tests
.\scripts\test.ps1

# 4. Launch the game (or pass -BotOnly for autonomous 4v4 spectator mode)
.\scripts\run.ps1

# 5. Package standalone Windows release into dist/
.\scripts\package.ps1
```
To launch the standalone packaged release directly:
```powershell
.\dist\Launch_Drone_Warfare.bat
```

## Controls
- `W / A / S / D`: Forward / Strafe Left / Backward / Strafe Right
- `Space / Left Ctrl`: Ascend / Descend
- `Left Shift`: Speed Boost
- `Mouse`: Look & Aim
- `Left Mouse Button`: Fire Active Energy Emitter
- `Right Mouse Button`: Precision Aim Zoom
- `1 / 2`: Select Pulse Emitter / Charged Energy Orb
- `Q`: Activate Defensive Energy Shield Dome
- `E`: Activate Core Overcharge Surge
- `V`: Toggle Third-Person Chase / First-Person Sensor Camera
- `Tab`: Hold for Live Scoreboard
- `M`: Toggle Expanded Tactical Minimap
- `F3`: Toggle Developer Diagnostics & Collision/AI Path Overlay
- `Esc`: Pause / Return

## Architecture & Documentation
- Visual Design Gallery: [docs/design/index.html](docs/design/index.html)
- Design Specification: [docs/DESIGN_SPECIFICATION.md](docs/DESIGN_SPECIFICATION.md)
- Architecture & Diagrams: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)
- GDD / SRS / TDD: [docs/GDD.md](docs/GDD.md), [docs/SRS.md](docs/SRS.md), [docs/TDD.md](docs/TDD.md)
- Test Plan & Progress: [docs/TEST_PLAN.md](docs/TEST_PLAN.md), [docs/PROGRESS.md](docs/PROGRESS.md)
- Academic CG Viva Guide: [docs/VIVA_GUIDE.md](docs/VIVA_GUIDE.md)

## Known Limitations
- Offline single-player vs AI only (no online multiplayer networking).
- Single arena (`NEON FOUNDRY`) implemented by design scope.
- Manual human mouse/keyboard play is verified via unit/bot-simulation tests and automated frame renders; interactive human feel testing should be performed directly via `dist\drone_warfare.exe`.
