# DESIGN SPECIFICATION — DRONE WARFARE: BATTLE FOR THE CORE

## 1. Visual Design System Overview

This document maps all ten visual design blueprints in `docs/design/` (viewable locally via [index.html](file:///c:/Users/gb/Desktop/Drone%20Warfare/docs/design/index.html)) directly to the C++17 / OpenGL 3.3 Core Profile implementation.

### Canonical Color Palette (`10-color-palette.svg`)

| Token | Hex | Normalized RGB | Usage |
|---|---|---|---|
| **Void Black** | `#080E19` | `(0.031, 0.055, 0.098)` | Sky dome base, exponential fog color, UI container background |
| **Metallic Steel** | `#263548` | `(0.149, 0.208, 0.282)` | Primary hull plates, industrial structures, barriers, UI borders |
| **Electric Cyan** | `#00D9FF` | `(0.000, 0.851, 1.000)` | Blue team emissives, player shield, reactor core, primary HUD accents |
| **Enemy Crimson** | `#FF365D` | `(1.000, 0.212, 0.365)` | Red team emissives, enemy nameplates, danger indicators |
| **Energy Violet** | `#985BFF` | `(0.596, 0.357, 1.000)` | Energy resource bar, charged orb projectiles, secondary reactor rings |
| **Warning Amber** | `#FFB020` | `(1.000, 0.690, 0.125)` | Industrial hazard trim, hit markers, spark bursts, low-hull alerts |
| **Interface White** | `#E6F6FF` | `(0.902, 0.965, 1.000)` | Primary crisp typography, core hot centers, reticle ticks |
| **Recovery Green** | `#4ADE80` | `(0.290, 0.871, 0.502)` | Hull integrity bars, energy recharge stations, respawn protection |

---

## 2. Screen-to-Implementation Mapping

### 2.1 Main Menu (`01-main-menu.svg`)
- **3D Scene Background**: `Renderer` renders an isolated dark industrial hangar bay with a glowing circular landing pad (`Torus` + emissive `Cylinder` + procedural floor grid).
- **Live 3D Preview**: The currently equipped drone class (`Phantom`, `Vanguard`, or `Titan`) hovers at `(0, 1.4, 0)` with sinusoidal bobbing (`y += 0.12 * sin(2.4 * t)`), slow turntable yaw rotation (`omega = 0.45 rad/s`), pulsating core emissive intensity, and pooled thruster exhaust particles.
- **2D Orthographic UI Overlay**: `UIManager` draws normalized (`[0..1]`) beveled sci-fi panels and interactive `Button` widgets on the left rail (`PLAY MATCH`, `DRONE HANGAR`, `ARENA SELECT`, `SETTINGS`, `STATISTICS`, `EXIT GAME`), plus top-right mode badge (`OFFLINE TDM`) and bottom status footer.

### 2.2 Procedural 3D Drone Models (`02-drone-models.svg`)
- Implemented by `PrimitiveMeshGenerator` and `DroneMeshBuilder` using indexed VAO/VBO/EBO meshes cached in `ResourceManager`.
- **Shared Primitive Library**: `CreateCuboid`, `CreateBevelledBox`, `CreateUVSphere`, `CreateCylinder`, `CreateCone`, `CreateTorus`, `CreateCapsule`, `CreateExtrudedHexPrism`, `CreateWingPanel`.
- **Distinct Silhouettes via Hierarchical Transform Trees**:
  1. **PHANTOM (Scout)**: Narrow tapered fuselage (`ExtrudedPolygon`), swept-back sharp delta wings, twin compact side thruster rings (`Torus` + inner `Cone` exhaust), dorsal fin, small central `UVSphere` energy core, twin sleek nose pulse emitters. Stats: `80 HP / 40 SP / 18 m/s / 12 DMG`.
  2. **VANGUARD (Assault)**: Hexagonal armored central hull, symmetrical horizontal wings with bevelled steel armor plates, two large side-mounted hover thrusters (`Torus` + `Cylinder` cowling), prominent central glowing circular core, twin dorsal stabilizer fins, dual forward emitter pods. Stats: `100 HP / 60 SP / 13 m/s / 18 DMG`.
  3. **TITAN (Heavy)**: Broad reinforced multi-layered chassis, thick dorsal armor plating, twin heavy armored turbine sponsons on stubby arms, quad energy indicator strips, oversized twin emitter barrels, high-output rear thruster array. Stats: `150 HP / 100 SP / 9 m/s / 25 DMG`.
- **Team Material Instancing**: Both teams reuse the exact same static GPU VBO/IBO meshes while switching material uniforms (`uAlbedo`, `uEmissiveColor`, `uEmissiveStrength`).

### 2.3 Neon Foundry Arena (`03-arena-blueprint.svg`)
- **World Coordinate Convention**: Right-handed Y-up (`+X` East/Red, `-X` West/Blue, `+Y` Up, `+Z` South, `-Z` North).
- **Dimensions**: `80.0m` wide (`X in [-40, +40]`), `60.0m` deep (`Z in [-30, +30]`), flight ceiling `Y in [0.5, 12.0]`.
- **Data-Driven Definition**: Loaded from `config/arena_neon_foundry.json` (with built-in fallback) by `ArenaBuilder`.
- **Visual Landmarks**:
  - Central cylindrical **Energy Reactor** at `(0, 0, 0)` with counter-rotating animated reactor rings (`Torus`), vertical glowing core column (`Cylinder` emissive), and rising ion particles.
  - **Blue Base** (`X = -34m`) and **Red Base** (`X = +34m`) spawn bays with glowing team floor strips, overhead gantry frames, and 4 spawn pads each.
  - **North & South Elevated Platforms** (`Y = 4.0m`) accessed via wide sloped aerial corridors, each hosting an **Energy Recharge Station** (`+25 energy/s`, `+6 shield/s` when hovering in radius `3.5m`).
  - Symmetrical **Metallic Barriers**, **Industrial Pillars**, **Overhead Pipes**, **Ventilation Units**, **Modular Perimeter Walls**, and procedural grid-textured metallic floor tiles.
- **Navigation & Collision**: Separate simplified `AABB` and vertical `Cylinder` obstacle volumes drive both physics sliding resolution and the 72-node 3D A* `NavigationGraph`.

### 2.4 Third-Person Gameplay & HUD (`04-third-person-gameplay.svg`)
- **Camera**: Positioned behind (`-4.8m`) and above (`+1.65m`) the player drone with exponential smoothing, wall-obstruction raycast pullback, and dynamic FOV expansion (`+8°`) during `LShift` boost.
- **HUD**:
  - Top-Center: `BLUE` score, match clock (`MM:SS`), `RED` score, and target limit (`25`).
  - Top-Left: Player `ELIMS / DEATHS` pill and scrolling 4-entry kill feed.
  - Top-Right: Circular radar minimap (`M` toggles expanded tactical view) plotting arena walls, reactor, allies, and enemy blips.
  - Center: Dynamic crosshair with hit-marker flash (`Warning Amber` / `Enemy Crimson`), reload/cooldown arc, and target distance readout.
  - Bottom-Left: `HULL` (`#4ADE80`), `SHIELD` (`#00D9FF`), Boost readiness (`[SHIFT]`), Camera indicator (`[V]`).
  - Bottom-Right: Active emitter (`[1] PULSE EMITTER` / `[2] CHARGED ORB`), `ENERGY` bar (`#985BFF`), `[Q] SHIELD` and `[E] OVERCHARGE` cooldown chips.
  - World-space projected nameplates and health bars above visible drones.

### 2.5 First-Person Sensor Camera (`05-first-person-gameplay.svg`)
- **Camera**: Mounted at forward sensor offset `(0, +0.18, -0.55)` in drone local space; suppresses local drone mesh rendering so no hull geometry clips the viewport.
- **Sensor HUD**: Renders corner visor brackets, scrolling compass heading tape, left velocity tape, right altitude tape (`0..12m`), pitch-reactive artificial horizon ticks, and target lock diamond.

### 2.6 Drone Hangar (`06-drone-hangar.svg`)
- Left rail cards for `PHANTOM`, `VANGUARD`, `TITAN`; interactive drag-to-orbit + auto-turntable 3D preview on pedestal; right telemetry panel with animated bar fills; `EQUIP` persists selection to `config/settings_user.json`; `BACK` returns to Main Menu.

### 2.7 Combat Visual Effects (`07-combat-effects.svg`)
- Implemented via pooled `ParticleSystem` (fixed capacity ring buffer, zero runtime heap allocation, quality-scaled emission multipliers) plus procedural shield dome mesh (`UVSphere` with additive Fresnel/hex shader).

### 2.8 Match Results (`08-match-results.svg`)
- Displays `VICTORY` (Cyan), `DEFEAT` (Crimson), or `DRAW` (Amber) header, MVP card, player K/D/Accuracy telemetry, full 8-drone Blue & Red scoreboard sorted by score, and `PLAY AGAIN` / `RETURN TO HANGAR`.

### 2.9 Settings Interface (`09-settings-interface.svg`)
- Interactive steppers and sliders for Resolution (`1280x720`, `1600x900`, `1920x1080`), Fullscreen toggle, Graphics Quality (`Low`, `Medium`, `High`), Particle Quality (`Low`, `Medium`, `High`), FOV (`60°-100°`), Mouse Sensitivity (`0.2x-3.0x`), Master/Music/Effects Volume, and Default AI Difficulty (`Easy`, `Normal`, `Hard`), with `APPLY`, `RESET DEFAULTS`, and `BACK`.

### 2.10 Graphics Pipeline Alignment
- **Vertex Layout**: `vec3 position`, `vec3 normal`, `vec2 uv`, `vec3 tangent/colorMask`.
- **Lighting**: 1 directional overhead foundry key light + dynamic point lights (Central Reactor Core `#00D9FF`, North/South Recharge Pads `#4ADE80`, active explosions/projectiles) + hemisphere ambient fill.
- **Materials**: Blinn-Phong specular highlights + Fresnel metallic rim + procedural GLSL panel grid seams + emissive self-illumination + exponential distance fog (`#080E19`).
