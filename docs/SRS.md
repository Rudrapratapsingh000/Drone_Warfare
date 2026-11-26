# Software Requirements Specification (SRS) — DRONE WARFARE

## 1. Purpose & Scope
Specifies the functional, performance, compatibility, and verification requirements for **DRONE WARFARE — Battle for the Core**, a native Windows desktop 3D application written in C++17 with OpenGL 3.3+ and FreeGLUT.

## 2. Functional Requirements

| ID | Category | Requirement |
|---|---|---|
| **FR-01** | Windowing | Open a 1280x720 resizable double-buffered OpenGL 3.3 Core Profile window via FreeGLUT; support fullscreen toggle. |
| **FR-02** | Procedural Geometry | Generate indexed VAO/VBO/EBO meshes for cuboids, bevelled panels, UV spheres, cylinders, cones, tori, capsules, rings, and custom polygons. |
| **FR-03** | Drone Classes | Render three visually distinct drone models (`Phantom`, `Vanguard`, `Titan`) in Blue and Red team materials using hierarchical transforms. |
| **FR-04** | Procedural Animation | Animate sinusoidal hover bob, smooth yaw, acceleration pitch, strafe banking, spinning thrusters, pulsing core, shield dome, boost flare, damage flash, destruction burst, and respawn materialization. |
| **FR-05** | Arena | Construct **Neon Foundry** (`80m x 60m x 12m`) from data-driven JSON with central reactor, elevated platforms, recharge pads, cover barriers, pillars, pipes, and enforced perimeter boundaries. |
| **FR-06** | Player Flight | Implement fixed-timestep (`1/60s`) 3D movement (`WASD`, `Space`, `LCtrl`, `LShift` boost, mouse look) with inertia, altitude clamping, and collision sliding. |
| **FR-07** | Cameras | Support Third-Person Chase (with wall obstruction pullback and boost FOV surge) and First-Person Sensor (with HUD visor and local model suppression), preserving orientation on toggle (`V`). |
| **FR-08** | Energy Combat | Implement Pulse Emitter (`1`) and Charged Energy Orb (`2`), swept segment collision checks, shield-first damage absorption, energy consumption/regeneration, `[Q]` shield dome, `[E]` secondary surge, and respawn with `2s` protection. |
| **FR-09** | Autonomous AI | Simulate 7 AI drones using an FSM, 3D A* pathfinding on a navigation graph, line-of-sight raycasts, staggered updates, energy/shield conservation, and Easy/Normal/Hard profiles. Support automated bot-only mode. |
| **FR-10** | Team Deathmatch | Track Blue/Red scores, match countdown (`3s`), match clock, eliminations/deaths/assists/damage/shots/hits/K/D/accuracy/MVP, Victory/Defeat/Draw outcomes, and clean match restart. |
| **FR-11** | User Interface | Provide Splash, Main Menu (live 3D hangar preview), Drone Hangar, Arena/Match Config, Gameplay HUD, Pause Menu, Settings, Tab Scoreboard, Match Results, and Career Statistics. |
| **FR-12** | Persistence | Save and load user settings (`config/settings_user.json`), selected drone chassis, and career statistics (`config/career_stats.json`) with safe defaults on missing/corrupt files. |
| **FR-13** | Audio | Provide procedural sci-fi sound effects and ambient/music synthesis via `miniaudio` (or graceful silent fallback if no audio device is present). |
| **FR-14** | Diagnostics | Provide `F3` developer debug overlay (FPS, frame time, entities, coordinates, AI states, optional collision/nav wireframe). |

## 3. Non-Functional Requirements
- **NFR-01 Performance**: Maintain >= 60 FPS on target Windows hardware (Intel Iris Xe / discrete GPU) at 1280x720 with 8 active drones and pooled particles.
- **NFR-02 Stability**: Fixed `dt = 1/60s` simulation accumulator with `maxFrameDt = 0.05s` clamp; zero memory or GPU resource leaks across consecutive match restarts.
- **NFR-03 Safety**: Prevent division by zero in K/D, accuracy, and normalization; clamp negative health/shield/energy values; isolate combat rules from rendering.
- **NFR-04 Maintainability**: Modular C++17 codebase separating core, platform, renderer, geometry, physics, gameplay, world, AI, effects, UI, and audio.
- **NFR-05 Portability & Packaging**: Self-contained Windows x64 Release bundle in `dist/` with required DLLs, shaders, and config files.
