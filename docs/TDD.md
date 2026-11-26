# Technical Design Document (TDD) — DRONE WARFARE

## 1. Technology Stack & Toolchain
- **Language**: C++17 (`-std=c++17`), compiled as 64-bit Windows (`x86_64-w64-mingw32`, GCC 16.2.0 UCRT POSIX threads).
- **Windowing / Context**: FreeGLUT 3.8.0 (built from local source into x64 static/shared target via CMake, requesting OpenGL 3.3 Core Profile with fallback handling).
- **GL Loader**: GLEW 2.3.1 (x64) or GLAD loader.
- **Math**: GLM (`glm::vec3`, `glm::vec4`, `glm::mat4`, `glm::quat`).
- **Config / Serialization**: `nlohmann/json` (`config/*.json` + user saves).
- **Typography & Textures**: `stb_truetype` rasterizing system/bundled TTF font into a crisp GL_R8 texture atlas for OpenGL 3.3 Core text rendering; procedural PBR-inspired surface patterns in GLSL.
- **Audio**: `miniaudio` single-header backend driving a lock-free procedural sound synthesizer (thruster hum, pulse shot, plasma orb, shield activation, shield hit, explosion, UI click, countdown beep, victory/defeat fanfare, ambient synth loop).
- **Testing**: Catch2 v3 / lightweight CTest unit & integration suite covering math, geometry, collision, combat, A*, TDM rules, and JSON persistence.

## 2. Core Simulation & Rendering Architecture

### 2.1 Fixed-Timestep Loop
FreeGLUT runs `glutMainLoopEvent()` or `glutIdleFunc` + `glutDisplayFunc` driven by a high-resolution `std::chrono::steady_clock` timer:
```cpp
constexpr double FIXED_DT = 1.0 / 60.0;
double frameDt = std::min(rawDt, 0.05); // clamp window-drag spikes
accumulator += frameDt;
while (accumulator >= FIXED_DT) {
    UpdateSimulation(static_cast<float>(FIXED_DT));
    accumulator -= FIXED_DT;
}
RenderFrame(frameDt);
glutSwapBuffers();
```
All gameplay transforms, velocities, projectile steps, cooldowns, and AI ticks run strictly inside `UpdateSimulation(FIXED_DT)`. Cosmetic hover bobbing, banking lag, thruster flicker, particle interpolation, and camera smoothing run at render/visual rate without mutating authoritative collision spheres.

### 2.2 OpenGL 3.3 Core Rendering Pipeline
- **RAII GPU Wrappers**: `Mesh` owns `vao_`, `vbo_`, `ebo_` via move-only semantics (`~Mesh()` deletes GL buffers); `Shader` owns `programId_` with file/source compile error diagnostics; `Framebuffer` owns FBO + color/depth textures for optional bloom/shadow passes.
- **Standard Vertex Format** (`Vertex`):
  - `layout(location=0) vec3 aPos;`
  - `layout(location=1) vec3 aNormal;`
  - `layout(location=2) vec2 aUV;`
  - `layout(location=3) vec3 aColorTint;` (supports per-part shading variation inside merged meshes)
- **Main Scene Shader (`scene.vert` / `scene.frag`)**:
  - Transforms vertices via `uModel`, `uView`, `uProj`, and normal matrix `mat3(transpose(inverse(uModel)))`.
  - Evaluates directional foundry sunlight + up to 8 dynamic point lights (Reactor Core, Recharge Stations, active explosions/orbs) using **Blinn-Phong shading** (`pow(max(dot(N, H), 0.0), shininess)`), **Fresnel metallic rim lighting**, **procedural panel seam grid** computed in fragment shader from world/UV coordinates, **emissive contribution**, and **exponential squared atmospheric fog** (`#080E19`).
  - Optional High-quality **Directional Shadow Map** (`2048x2048` depth FBO) and **HDR Bloom Post-Process** (half-res ping-pong Gaussian blur FBOs composited onto screen).
- **2D UI Shader (`ui.vert` / `ui.frag`)**:
  - Orthographic projection `[0, width] x [height, 0]` for pixel-sharp quads, gradients, angled sci-fi panels, and glyph quads sampled from the `stb_truetype` atlas.
- **Particle Shader (`particle.vert` / `particle.frag`)**:
  - Camera-facing billboarded quads rendered in two passes: alpha-blended smoke/debris followed by additive-blended (`GL_SRC_ALPHA, GL_ONE`) energy sparks, thruster plumes, and trails with `glDepthMask(GL_FALSE)`.

### 2.3 Collision & Physics (`Physics`)
- **Static World Obstacles**: `std::vector<AABB>` (walls, barriers, platforms) and `std::vector<CylinderObstacle>` (central reactor core column, arena pillars).
- **Dynamic Drone Bounds**: Authoritative sphere (`center`, `radius` per drone class: Phantom `0.85m`, Vanguard `1.05m`, Titan `1.35m`).
- **Sliding Resolution**: Sphere-vs-AABB and Sphere-vs-Cylinder push-out iteratively resolves penetration normals, clamping velocity along blocked normal while preserving tangential sliding so drones never snag on corners.
- **Swept Projectile Checks**: Every projectile tests segment `[prevPos, nextPos]` against arena AABBs/cylinders first (closest `t` wins) and then segment-vs-sphere against enemy drones (excluding owner and spawn-protected targets).

### 2.4 Artificial Intelligence (`AI`)
- **NavigationGraph**: ~72 3D waypoints arranged across North Route, Center Reactor, South Route, Blue/Red Base approaches, Elevated Platforms, and Recharge Pads across Low (`2.2m`), Mid (`4.5m`), and High (`7.5m`) altitude bands, automatically pruned against static obstacles.
- **A* Pathfinder**: Computes obstacle-free 3D waypoint paths with Euclidean heuristic and string-pulling LOS smoothing.
- **BotStateMachine**: States `{Spawning, Patrolling, Navigating, Engaging, Evading, Recovering, Respawning}`.
- **Staggered Updates**: Each tick updates full target perception & A* planning for 1–2 bots round-robin (`~15 Hz` tactical decision cadence), while steering/aiming/firing interpolates smoothly every `60 Hz` tick.
- **Difficulty Profiles** (`config/ai.json`):
  - `Easy`: `0.45s` reaction delay, `6.5°` aim jitter, bursts every `0.40s`.
  - `Normal`: `0.22s` reaction delay, `3.0°` aim jitter, bursts every `0.24s`.
  - `Hard`: `0.10s` reaction delay, `1.2°` aim jitter, active evasion & recharge seeking.

### 2.5 Technical Risks & Mitigations
1. **FreeGLUT OpenGL 3.3 Core vs Compatibility Context on Intel Iris Xe**: Use `glutInitContextVersion(3, 3)` + `glutInitContextProfile(GLUT_CORE_PROFILE)` and bind a valid VAO globally before draw calls; provide diagnostic logging of `GL_VENDOR`/`GL_RENDERER`/`GL_VERSION`.
2. **Mouse Lock & Focus during Menus vs Gameplay**: Only warp cursor (`glutWarpPointer`) during `Playing`/`Countdown` when window has focus; immediately release cursor in `Paused`, `MainMenu`, `Settings`, `Results`.
3. **Rapid Match Restart State Leaks**: Encapsulate all mutable match entities (`drones_`, `projectiles_`, `particles_`, `killFeed_`, `matchTimer_`, `scores_`) inside `MatchSession`, reconstructed cleanly on restart while GPU meshes/shaders persist in `ResourceManager`.
