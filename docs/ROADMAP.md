# Development Roadmap — DRONE WARFARE: Battle for the Core

| Phase | Scope & Deliverables | Acceptance Gate | Status |
|---|---|---|---|
| **Phase 0** | Environment audit, WinLibs GCC 16 x64 toolchain, directory tree, 10 visual design SVGs + HTML gallery, GDD/SRS/TDD/Architecture/Test Plan | Toolchain verified, design gallery complete, docs created | In Progress |
| **Phase 1** | CMake + Ninja build, Git repo init, FreeGLUT + GLEW OpenGL 3.3 Core window, InputManager, Logger, Timer, GameStateManager | Compiles cleanly, opens 1280x720 GL 3.3 window, handles resize/input | Pending |
| **Phase 2** | GLSL Blinn-Phong + Fresnel + Fog shaders, RAII Mesh/Shader, PrimitiveMeshGenerator, Camera, LightingSystem | Lit rotating procedural shapes rendered at 60+ FPS | Pending |
| **Phase 3** | Procedural Phantom, Vanguard, Titan drone meshes, hierarchical animations (hover, pitch, bank, thrusters, core pulse) | All 3 classes distinguishable by silhouette + blue/red team variants | Pending |
| **Phase 4** | Neon Foundry (80x60x12m) data-driven arena, central reactor, platforms, recharge stations, static AABB/Cylinder collisions, 3D nav graph | Arena renders cleanly; collision bounds & nav graph validated | Pending |
| **Phase 5** | 3D arcade flight physics (WASD/Space/Ctrl/Shift boost), mouse look, 3rd-person obstructed chase camera, 1st-person sensor camera | Smooth flight inside bounds without wall penetration; V switches cameras | Pending |
| **Phase 6** | Pulse & Charged Orb emitters, swept raycast hit detection, shield-first damage, Q shield dome, E surge, energy regen, pooled particles, respawn | Combat loop works end-to-end with particle VFX & spawn protection | Pending |
| **Phase 7** | 7 autonomous AI bots (ECHO-01..AXIS-03 vs RAVEN-01..OMEGA-04), FSM, A* pathfinder, LOS checks, Easy/Normal/Hard, bot-only test mode | Bots navigate without getting stuck, obey LoS/energy, fight fairly | Pending |
| **Phase 8** | Full Team Deathmatch rules (3s countdown, 5:00 clock, 25 score limit, Victory/Defeat/Draw, MVP, K/D/Acc, clean match restart) | Playable 4v4 TDM matches run start-to-finish & restart cleanly | Pending |
| **Phase 9** | All 10 UI screens (Splash, Main Menu, Hangar, Config, HUD + Minimap, Pause, Settings, Scoreboard, Results, Career Stats) | All buttons interactive; settings & career stats persist to JSON | Pending |
| **Phase 10** | Optional shadow mapping, HDR bloom / glow, graphics quality presets (Low/Med/High), procedural `miniaudio` synth SFX & music | Audio plays cleanly w/ fallback; High/Med/Low presets scale smoothly | Pending |
| **Phase 11** | Automated unit/integration tests, live gameplay verification, FPS benchmarking, Viva Guide & README, Windows `dist/` release package | All automated tests pass; standalone `dist/` binary verified | Pending |
