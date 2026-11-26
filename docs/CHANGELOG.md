# Changelog — DRONE WARFARE: Battle for the Core

## [1.0.0] - Complete Playable Release (Phases 0–11)
- **Phase 0**: Audited environment, created 10-sheet SVG visual design suite (`docs/design/`), HTML gallery, and engineering documentation.
- **Phase 1–2**: Configured CMake + Ninja + WinLibs GCC 16.2.0 x64 with FreeGLUT 3.8.0 and GLEW 2.3.1; implemented OpenGL 3.3 Core renderer with Blinn-Phong shading, Fresnel rims, directional PCF shadows, HDR bloom, sky dome, and instanced particles.
- **Phase 3–4**: Built procedural `Phantom`, `Vanguard`, and `Titan` 3D meshes (`PrimitiveMeshGenerator` & `DroneMeshBuilder`) and **Neon Foundry** (`80x60x12m`) with A* `NavigationGraph`.
- **Phase 5–8**: Implemented 3D arcade flight, obstructed 3rd-person and 1st-person cameras, Pulse/Orb energy combat, `[Q]` Shield Dome, `[E]` Core Surge, 7 autonomous AI bots, and full 4v4 Team Deathmatch lifecycle.
- **Phase 9–11**: Built 10 interactive futuristic UI screens (`stb_truetype` fonts), procedural `miniaudio` sound synthesizer, `F3` diagnostics + wireframe debug visualizer, Catch2 test suite, `VIVA_GUIDE.md`, and standalone Windows `dist/` release bundle.
