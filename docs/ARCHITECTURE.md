# System Architecture — DRONE WARFARE: Battle for the Core

## 1. High-Level Module Architecture

```mermaid
flowchart TB
    subgraph Platform ["Platform & Core"]
        APP["Application / Game Loop (60Hz Fixed Step)"]
        WIN["Window (FreeGLUT + OpenGL 3.3 Core)"]
        INP["InputManager (Keyboard, Mouse, Focus)"]
        CFG["Configuration (nlohmann/json)"]
        GSM["GameStateManager"]
    end

    subgraph Simulation ["Authoritative Simulation"]
        MATCH["MatchManager (TDM Rules, Clock, MVP)"]
        WORLD["Arena & ArenaBuilder (Neon Foundry 80x60x12)"]
        PHYS["CollisionSystem (Sphere-AABB, Sphere-Cyl, Swept Ray)"]
        COMBAT["CombatSystem & ProjectileSystem"]
        AI["AIController / FSM / A* Pathfinder / Perception"]
        DRONE["Drone Entities (Phantom, Vanguard, Titan)"]
    end

    subgraph Presentation ["Rendering, VFX, UI & Audio"]
        REN["Renderer (Blinn-Phong, Shadows, Bloom, Fog)"]
        GEO["Geometry Builders (Primitives, Drones, Arena)"]
        RES["ResourceManager (Mesh & Shader RAII Cache)"]
        VFX["ParticleSystem (Pooled Additive/Alpha)"]
        UI["UIManager (Menus, Hangar, HUD, Minimap, Results)"]
        AUD["AudioManager (miniaudio Procedural Synth)"]
    end

    APP --> WIN
    APP --> INP
    APP --> GSM
    APP --> CFG
    GSM --> MATCH
    MATCH --> DRONE
    MATCH --> COMBAT
    DRONE --> PHYS
    COMBAT --> PHYS
    PHYS --> WORLD
    AI --> WORLD
    AI --> DRONE
    APP --> REN
    REN --> RES
    RES --> GEO
    REN --> VFX
    APP --> UI
    APP --> AUD
```

## 2. Game State Machine

```mermaid
stateDiagram-v2
    [*] --> Splash
    Splash --> MainMenu : Assets Ready / Key Press
    MainMenu --> Hangar : Drone Hangar
    MainMenu --> MatchConfiguration : Play Match / Arena Select
    MainMenu --> Settings : Settings
    MainMenu --> Statistics : Statistics
    MainMenu --> Exit : Exit Game
    Hangar --> MainMenu : Back
    Settings --> MainMenu : Back (From Menu)
    Settings --> Paused : Back (From Pause)
    Statistics --> MainMenu : Back
    MatchConfiguration --> Loading : Deploy
    MatchConfiguration --> MainMenu : Back
    Loading --> Countdown : Arena & Bots Ready
    Countdown --> Playing : 3.0s Timer Complete
    Playing --> Paused : Escape
    Paused --> Playing : Resume
    Paused --> Settings : Settings
    Paused --> Countdown : Restart Match
    Paused --> MainMenu : Return to Lobby
    Paused --> Exit : Exit Game
    Playing --> Results : Score Limit or Timer Expired
    Results --> Countdown : Play Again
    Results --> Hangar : Return to Hangar
    Results --> MainMenu : Main Menu
```

## 3. Fixed-Timestep Frame Execution Order

```mermaid
sequenceDiagram
    participant Loop as Game::Tick(rawDt)
    participant Input as InputManager
    participant Sim as Simulation (1/60s)
    participant Vis as Visuals & Particles
    participant GPU as Renderer & UI

    Loop->>Input: Poll state & mouse deltas
    loop while accumulator >= 1/60s
        Loop->>Sim: Update PlayerController & AI (staggered)
        Sim->>Sim: Integrate velocity, clamp bounds, resolve AABB/Cylinder collisions
        Sim->>Sim: Step projectiles (swept raycasts) & process shield/hull damage
        Sim->>Sim: Update energy/shield regen, recharge pads, respawn timers, TDM score
    end
    Loop->>Vis: Interpolate hover/bank/thrusters, update pooled particles, update audio
    Loop->>GPU: Render 3D scene (Shadow pass -> Scene pass -> Bloom/Glow -> Particles)
    Loop->>GPU: Render Orthographic 2D HUD / Menus / Scoreboard / F3 Debug
    Loop->>GPU: glutSwapBuffers()
```
