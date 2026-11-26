# Visual Reconstruction & Reference Analysis — DRONE WARFARE

This document tracks the visual overhaul from baseline v1.0.0 (`docs/screenshots/before/`) to reconstructed v2.0.0 (`docs/screenshots/after/` and `docs/screenshots/models/`) against the 8 target concept & orthographic reference boards stored in `docs/references/`.

---

## 1. Reference Sheets Inventory

| File | Primary Target |
|---|---|
| `docs/references/ref_06_drone_models_orthographic.jpg` | **Primary Drone Geometry Sheet** — Front, Side, Top, Silhouette & Perspective views for `Phantom`, `Vanguard`, `Titan` |
| `docs/references/ref_08_neon_foundry_materials.jpg` | **Primary Environment & Material Sheet** — Neon Foundry architecture, Central Reactor, catwalks, fans, banners, crates, 6 PBR material swatches |
| `docs/references/ref_07_complete_design_board.jpg` | **Primary Complete UI/HUD/Presentation Board** — Main Menu, 3D Vanguard blueprint, 3rd-Person & 1st-Person PC HUDs, Hangar, Settings, Match Results, VFX cards |
| `docs/references/ref_01_main_menu.jpg` | Hangar lighting, dual orange+cyan concentric platform rings, main menu framing |
| `docs/references/ref_02_arena_overview.jpg` | Top-down industrial arena hierarchy, glowing cyan core, blue/red base banners |
| `docs/references/ref_03_gameplay_3rd_concept.jpg` | Rear-chase combat framing, twin blue thrusters, hex shield domes |
| `docs/references/ref_04_hangar_lineup.jpg` | 3-class visual comparison on lit display pedestals |
| `docs/references/ref_05_vfx_sheet.jpg` | Hex shield dome, plasma trail, explosion, thruster jet, sparks, reactor beam, smoke, debris |

---

## 2. Verification Screenshots Inventory
- **Before (v1.0.0 Baseline)**: `docs/screenshots/before/{menu,hangar,gameplay,firstperson,settings,gameplay_debug}.png`
- **Multi-Angle 3D Model & Reactor Inspection**: `docs/screenshots/models/{Phantom,Vanguard,Titan}_{persp,front,rear,side,top}.png` + `arena_overview.png`
- **After (v2.0.0 Overhaul)**: `docs/screenshots/after/{menu,hangar,gameplay,firstperson,settings,results,gameplay_debug}.png`

---

## 3. Detailed Reference-to-Implementation Checklist

### A. Drone 3D Reconstruction (`assets/models/drones/*.obj` via `tools/generate_models.py`)
1. **PHANTOM (Scout — 2,108 verts / 4,108 tris)**:
   - [x] Elongated dart fuselage with sharp nose, recessed chin sensor core, angular multi-panel dorsal carapace & carbon inlay
   - [x] Deeply swept-back mechanical delta wings with illuminated cyan leading strips & flush orange wing root chevrons
   - [x] Twin outward-canted upper tail stabilizer fins + dual forward emitters
   - [x] Two compact cylindrical side axial propulsion pods with rotating intake fan blades, cyan front/rear rings, and rear exhaust flame cones
2. **VANGUARD (Hero Balanced Assault — 2,358 verts / 4,524 tris)**:
   - [x] Hexagonal faceted central chassis with layered brushed-titanium upper carapace and dark gunmetal underbody
   - [x] Unobstructed recessed circular front optical core + detailed rear propulsion bay (twin angled nozzles + cyan exhaust cones)
   - [x] Two wide horizontal circular hover thruster ducts with mechanical connecting strut arms, spinning 4-blade rotors, and 4 segmented cyan glow arcs
   - [x] Dual swept dorsal stabilizer fins + dual downward ventral stabilizer fins with orange trim & side 3-bar cyan vent grilles
3. **TITAN (Heavy Armored Drone — 2,075 verts / 3,978 tris)**:
   - [x] Wide, chunky 8-sided reinforced armored chassis with stepped dorsal carapace blocks
   - [x] Massive faceted side propulsion pods on heavy girder arms with upper turbine collars & spinning 5-blade intake fans
   - [x] Large recessed cyan central optical core + twin chin vents + **violet (`#985BFF`) 3-bar front/side vents & rear turbine thruster rings**
   - [x] Diagonal yellow-and-black hazard striping on sloped shoulder plates & upper pod armor

### B. PBR Material & Texture Library (`assets/textures/pbr/*.png` via `tools/generate_textures.py`)
Every material uses synthesized 1024x1024 (2048x2048 floor) maps (`albedo`, `normal`, `metallic`, `roughness`, `ao`, optional `emissive`):
- [x] `titanium_armor`, `dark_gunmetal`, `painted_steel`, `carbon_fiber`
- [x] `industrial_concrete`, `hazard_stripes`, `warning_orange`
- [x] `floor_grating`, `foundry_floor` (2048x2048), `rubber`, `glass`
- [x] `team_banner_blue`, `team_banner_red`, `control_panel`

### C. OpenGL 3.3 Core PBR Renderer Upgrade (`src/renderer/*`, `shaders/*`)
- [x] **Cook-Torrance GGX PBR BRDF** (`D_GGX`, `G_Smith`, `F_Schlick`) in linear HDR space (`GL_SRGB8_ALPHA8`)
- [x] **Tangent-space Normal Mapping** (`vTBN` constructed from `Vertex::tangent`) + Packed ORM (`AO/Roughness/Metallic`)
- [x] **Procedural Analytical Cubemap IBL** (`Cubemap::CreateProceduralEnvironment`, mip-mapped diffuse & roughness-mip specular reflections)
- [x] **Half-Resolution View-Space SSAO** (`gbuffer.frag` + `ssao.frag` + edge-aware `ssao_blur.frag`)
- [x] **2048x2048 3x3 PCF Directional Shadows** + 16 dynamic contrasting Cyan / Violet / Amber / Crimson / Green point lights
- [x] **RGBA16F HDR Framebuffer + Soft-Knee Threshold Bloom + ACES Filmic Tone Mapping + Optional 4x MSAA + Inline FXAA + Gamma 2.2**

### D. Neon Foundry Environment & Central Reactor (`src/world/ArenaRenderer.cpp`)
- [x] **Central Reactor Landmark**: Multi-tier octagonal layered base with cyan & amber light strips, 4 radial buttress struts, translucent glass containment shell (`alpha`), inner cyan+violet plasma column, orbiting helical plasma arcs, 3 counter-rotating segmented reactor rings, and volumetric core halo.
- [x] **Industrial Architecture**: Reflective tiled foundry floor with cyan lane conduits, grated elevated catwalks with orange safety railings & stairs, spinning wall exhaust fans (`wall_fan_housing.obj` + `wall_fan_blades.obj`), glowing Cyan/Crimson `portal_gate.obj` team arches, hanging Blue/Red winged team banners (`banner.obj`), control kiosks, reinforced crates, concrete hazard barriers, overhead coolant pipes, and subtle additive skylight light shafts.

### E. VFX, UI & Settings Redesign (`src/effects/ParticleSystem.cpp`, `src/ui/*`)
- [x] Multi-stage explosion bursts (`EmitDestruction`), horizontal shockwave rings (`EmitShockwaveRing`), double respawn helix columns, additive drone exhaust flame cones, and configurable combat camera shake.
- [x] Redesigned `MainMenu` (wing emblem + custom vector icons), `Hangar` (class schematic silhouettes + mini telemetry bars + interactive turntable), `Gameplay HUD` (top-left circular Radar minimap, top-center score header, bottom-left Hull/Shield/Energy bars, bottom-center `[Q][E][LShift]` ability cards, bottom-right weapon emitter card, zero virtual touchsticks), `First-Person` angular cockpit bezel, `Settings` (categorized left rail + toggles for `Low`/`Medium`/`High`/`Ultra`, Resolution, Fullscreen, `Off`/`FXAA`/`MSAA + FXAA`, Shadows, Bloom, SSAO, Volumetric Fog, Particle Quality, Camera Shake, FOV, Controls, Audio, AI Difficulty), and `Results` (score badges + MVP card + 4v4 scoreboard).
