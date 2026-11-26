# Test Plan — DRONE WARFARE: Battle for the Core

## 1. Automated Unit & Integration Tests (`tests/`)

| ID | Suite | What Is Verified | Pass Criteria |
|---|---|---|---|
| **UT-01** | Math & Vectors | Vector clamping, angle wrapping, projection, ray-segment transforms | Zero NaNs; exact epsilon match (`1e-4`) |
| **UT-02** | Procedural Geometry | All primitive builders (cuboid, bevel box, UV sphere, cylinder, cone, torus, capsule, polygon) | Non-empty indexed buffers, valid vertex indices `< vCount`, unit normals |
| **UT-03** | Collision Physics | Sphere-vs-AABB pushout, Sphere-vs-Cylinder pushout, swept segment vs AABB/Sphere | Zero penetration post-resolution; accurate closest hit `t` |
| **UT-04** | Arena Boundaries | Movement clamping within `X[-40,40]`, `Y[0.5,12]`, `Z[-30,30]` | Position remains inside playable arena on extreme velocity inputs |
| **UT-05** | Drone Flight | Acceleration, inertia damping, boost speed cap, altitude bounds | Smooth velocity ramp; boost increases speed and consumes energy |
| **UT-06** | Combat & Shields | Shield absorbs before hull, Q dome mitigation, shield regen delay, energy non-negative | Exact remaining shield/hull math; energy clamped `>= 0` |
| **UT-07** | Projectiles | Lifetime expiry, swept collision stopping on walls, friendly-fire suppression | Expired bolts deactivate; allies take `0` damage by default |
| **UT-08** | Respawn & Protection | Elimination triggers once, 3s countdown, full stat restore, 2s spawn protection | No double-kill scoring; invulnerable during 2s spawn aura |
| **UT-09** | AI Pathfinding & Perception | 3D A* finds valid route between Blue/Red bases around Reactor; team filter; LOS | Path exists, waypoints clear static AABBs, bots ignore friendly targets |
| **UT-10** | TDM & Statistics | Scoring to limit, timer win, equal-score Draw, zero-division safe K/D & Accuracy, match restart | Accurate MVP selection; clean reset of scores, timers, and entities |
| **UT-11** | State Machine & Config | Valid/invalid `GameStateManager` transitions; JSON settings & career stats save/load | Persisted JSON round-trips identically; invalid files fall back safely |
| **IT-01** | Headless Bot Match | Simulated 4v4 AI-only TDM match steps at `1/60s` without crashes | Bots navigate, deal damage, score eliminations, respawn, and finish match |

## 2. Manual Visual & Gameplay Verification Checklist
- [ ] Launch executable -> Splash transitions cleanly to Main Menu with animated 3D drone.
- [ ] Hangar switches between Phantom, Vanguard, Titan with distinct 3D geometry and persists selection.
- [ ] Arena & Config deploys into 3s Countdown and active 4v4 Neon Foundry match.
- [ ] WASD / Space / LCtrl / LShift / Mouse flight & V camera switch (3rd-person <-> 1st-person) operate smoothly.
- [ ] Pulse [1], Orb [2], Shield [Q], Surge [E], Recharge Pads, Tab Scoreboard, M Minimap, F3 Debug, Esc Pause all respond accurately.
- [ ] Match ends at score limit / timer expiration -> Results screen -> Play Again resets cleanly.
- [ ] Standalone `dist/drone_warfare.exe` runs outside the build directory with all DLLs, shaders, and configs bundled.
