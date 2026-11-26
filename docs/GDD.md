# Game Design Document (GDD) — DRONE WARFARE: Battle for the Core

## 1. High Concept
**DRONE WARFARE — Battle for the Core** is a fast-paced offline 3D sci-fi arcade combat game built from scratch in C++17 and OpenGL 3.3 Core Profile. Two squads of autonomous and player-piloted combat drones clash inside **Neon Foundry**, an industrial energy-refining arena centered around an active plasma reactor core. Every 3D drone, arena structure, particle burst, HUD graphic, and audio effect is generated procedurally without external 3D asset packs or commercial game engines.

## 2. Core Pillars
1. **Immediate 6-DOF Arcade Flight**: Crisp acceleration, inertial damping, vertical thrusters, boost surges, and dynamic pitch/roll banking.
2. **Silhouette-Distinct Drone Classes**: Three playable chassis (`Phantom`, `Vanguard`, `Titan`) with distinct procedural geometry and tactical trade-offs.
3. **Readable Sci-Fi Combat**: High-contrast Electric Cyan (`#00D9FF`) vs Enemy Crimson (`#FF365D`) visual language against Void Black (`#080E19`) and Metallic Steel (`#263548`).
4. **Fair Autonomous 4v4 Team Deathmatch**: Seven AI bots (`ECHO-01`, `NOVA-02`, `AXIS-03` vs `RAVEN-01`, `VIPER-02`, `SPECTRE-03`, `OMEGA-04`) governed by the exact same energy, shield, cooldown, and line-of-sight rules as the human pilot.

## 3. Game Mode: Offline Team Deathmatch
- **Teams**: Blue (1 Human + 3 AI) vs Red (4 AI). Optional Bot-Only Spectator/Test mode supported via CLI/config.
- **Win Condition**: First team to reach `25` eliminations (configurable: 10–50) or highest score when the `5:00` clock expires (configurable: 2–15 min). Ties result in a **DRAW**.
- **Respawn Loop**: `3.0s` respawn timer followed by `2.0s` of spawn protection (`#4ADE80` shimmer aura; suppressed immediately if the protected drone fires or until timer expires).

## 4. Drone Roster & Balance

| Class | Role | Hull | Shield | Max Speed | Energy Damage | Boost Speed | Visual Identity |
|---|---|---|---|---|---|---|---|
| **PHANTOM** | Scout | 80 | 40 | 18.0 m/s | 12 | 26.0 m/s | Swept narrow delta wings, compact hull, twin micro-thrusters |
| **VANGUARD** | Assault | 100 | 60 | 13.0 m/s | 18 | 19.5 m/s | Hexagonal hull, prominent circular core, dual side hover rings |
| **TITAN** | Heavy | 150 | 100 | 9.0 m/s | 25 | 14.0 m/s | Broad reinforced hull, armored turbine sponsons, multi-node core |

## 5. Energy Combat & Abilities
- **Primary Emitter [1] — Pulse Emitter**: High-velocity cyan/crimson bolts (`58 m/s`), fast cooldown (`0.18s`), low energy cost (`7`), crisp precision.
- **Secondary Emitter [2] — Charged Energy Orb**: Violet/crimson plasma sphere (`32 m/s`), high impact damage (`2.2x` class damage + `2.8m` splash radius), `0.65s` cooldown, `24` energy cost.
- **Defensive Ability [Q] — Energy Shield Dome**: Projects an active protective energy barrier for `3.5s` (absorbs `70%` incoming damage and accelerates shield regeneration), `10.0s` cooldown, `25` energy cost.
- **Tactical Ability [E] — Core Surge**: Unleashes an instant overcharge pulse that restores `35` energy, boosts fire rate by `35%` for `4.0s`, and emits a knockback shockwave (`12.0s` cooldown).
- **Resource Loop**: Energy (`0..100`) regenerates passively (`14/s` after `0.6s` idle) and rapidly (`+25/s`) inside North/South Recharge Stations. Passive shields regenerate (`10/s`) after `3.5s` without taking damage.

## 6. Arena: Neon Foundry (80m x 60m x 12m)
- Symmetrical East-West layout: Blue Base (`X = -34m`), Red Base (`X = +34m`), Central Energy Reactor (`0, 0`), North & South elevated platforms (`Y = 4.0m`) with Recharge Stations, flanking barriers, pillars, pipes, and overhead lighting rigs.

## 7. Camera & Controls
- **Third-Person Chase** (default) & **First-Person Sensor** (`V` toggle); **Precision Aim** (`RMB`) reduces FOV and sensitivity for long-range shots.
- Controls: `WASD` horizontal, `Space`/`LCtrl` vertical, `LShift` boost, `Mouse` yaw/pitch, `LMB` fire, `RMB` precision zoom, `Q`/`E` abilities, `1`/`2` emitters, `V` camera, `Tab` scoreboard, `M` expanded minimap, `Esc` pause/back, `F3` debug HUD.
