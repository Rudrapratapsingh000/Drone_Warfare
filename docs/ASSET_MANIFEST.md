# Asset Manifest — DRONE WARFARE: Battle for the Core

All 3D models, environment geometry, shaders, particle textures, sound effects, and concept blueprints are **100% original or procedurally generated in C++/GLSL**, eliminating external 3D asset dependencies.

| Asset / Resource | Location | Origin / Generator | License |
|---|---|---|---|
| **3D Drone Meshes** (Phantom, Vanguard, Titan) | `src/geometry/DroneMeshBuilder.cpp` | Procedural C++ indexed VAO/VBO generator | Project MIT |
| **Neon Foundry Arena Geometry** | `src/world/ArenaBuilder.cpp` & `config/arena_neon_foundry.json` | Procedural C++ modular primitives + JSON layout | Project MIT |
| **GLSL Shaders** | `shaders/*.vert`, `shaders/*.frag` | Original GLSL 330 Core shaders | Project MIT |
| **Visual Design SVG Gallery** | `docs/design/*.svg`, `docs/design/index.html` | Original programmatic SVG blueprints | Project MIT |
| **Procedural Audio SFX & Synth Music** | `src/audio/AudioManager.cpp` | Real-time PCM procedural synthesis via `miniaudio` | Project MIT |
| **Orbitron & Share Tech Mono Fonts** | `assets/fonts/` | Google Fonts (Matt McInerney / Carrois Apostrophe) | SIL Open Font License 1.1 |
| **Third-Party C/C++ Libraries** | `third_party/` & system SDKs | FreeGLUT, GLEW, GLM, nlohmann/json, stb, miniaudio, Catch2 | See `THIRD_PARTY_NOTICES.md` |
