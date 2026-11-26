#include <catch_amalgamated.hpp>

#include "core/Configuration.hpp"
#include "core/GameStateManager.hpp"
#include "core/Time.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"
#include "geometry/DroneMeshBuilder.hpp"
#include "geometry/ModelLoader.hpp"
#include "effects/ParticleSystem.hpp"
#include "physics/CollisionSystem.hpp"
#include "world/Arena.hpp"
#include "ai/NavigationGraph.hpp"
#include "entities/Drone.hpp"
#include "gameplay/MatchManager.hpp"

#include <cmath>

TEST_CASE("Configuration loads defaults and persists user settings", "[core][config]") {
    dw::Configuration cfgLoader;
    dw::GameConfig cfg;
    REQUIRE(cfgLoader.LoadAll("config", cfg));

    REQUIRE(cfg.droneClasses[0].name == "Phantom");
    REQUIRE(cfg.droneClasses[0].maxHealth == Catch::Approx(80.0f));
    REQUIRE(cfg.droneClasses[1].name == "Vanguard");
    REQUIRE(cfg.droneClasses[1].maxHealth == Catch::Approx(100.0f));
    REQUIRE(cfg.droneClasses[2].name == "Titan");
    REQUIRE(cfg.droneClasses[2].maxHealth == Catch::Approx(150.0f));

    const std::string tempPath = "build/test_settings_user.json";
    cfg.controls.mouseSensitivity = 1.75f;
    cfg.match.playerDrone = dw::DroneClass::Titan;
    REQUIRE(cfgLoader.SaveUserSettings(tempPath, cfg));

    dw::GameConfig reloaded = dw::Configuration::CreateDefaults();
    REQUIRE(cfgLoader.LoadUserSettings(tempPath, reloaded));
    REQUIRE(reloaded.controls.mouseSensitivity == Catch::Approx(1.75f));
    REQUIRE(reloaded.match.playerDrone == dw::DroneClass::Titan);
}

TEST_CASE("GameStateManager enforces valid transitions", "[core][state]") {
    dw::GameStateManager gsm;
    REQUIRE(gsm.Current() == dw::GameState::Splash);
    REQUIRE_FALSE(gsm.TransitionTo(dw::GameState::Playing));
    REQUIRE(gsm.TransitionTo(dw::GameState::MainMenu));
    REQUIRE(gsm.TransitionTo(dw::GameState::Settings));
    REQUIRE(gsm.SettingsReturnTarget() == dw::GameState::MainMenu);
    REQUIRE(gsm.TransitionTo(dw::GameState::MainMenu));
    REQUIRE(gsm.TransitionTo(dw::GameState::MatchConfiguration));
    REQUIRE(gsm.TransitionTo(dw::GameState::Loading));
    REQUIRE(gsm.TransitionTo(dw::GameState::Countdown));
    REQUIRE(gsm.TransitionTo(dw::GameState::Playing));
    REQUIRE(gsm.TransitionTo(dw::GameState::Paused));
    REQUIRE(gsm.TransitionTo(dw::GameState::Settings));
    REQUIRE(gsm.SettingsReturnTarget() == dw::GameState::Paused);
    REQUIRE(gsm.TransitionTo(dw::GameState::Paused));
    REQUIRE(gsm.TransitionTo(dw::GameState::Playing));
    REQUIRE(gsm.TransitionTo(dw::GameState::Results));
}

TEST_CASE("Fixed timestep Time accumulator consumes 1/60s steps safely", "[core][time]") {
    dw::Time t;
    t.AddAccumulator(0.05);
    int steps = 0;
    while (t.ConsumeFixedStep()) {
        ++steps;
    }
    REQUIRE(steps == 3);
}

TEST_CASE("Procedural primitives produce valid indexed geometry with unit normals", "[geometry]") {
    auto verifyMesh = [](const dw::MeshData& m) {
        REQUIRE(m.IsValid());
        REQUIRE(m.indices.size() % 3 == 0);
        for (const auto& v : m.vertices) {
            const float nLen = glm::length(v.normal);
            REQUIRE(nLen == Catch::Approx(1.0f).margin(1e-3f));
        }
    };

    verifyMesh(dw::PrimitiveMeshGenerator::CreateCuboid({1.0f, 0.5f, 0.8f}));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateBevelledPanel({1.0f, 0.3f, 0.7f}, 0.08f));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateUVSphere(0.5f, 16, 12));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateCylinder(0.5f, 0.4f, 2.0f, 16, true));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateCone(0.6f, 1.4f, 16, true));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateTorus(1.0f, 0.2f, 20, 12));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateCapsule(0.3f, 1.0f, 12, 6));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateCircularRing(0.6f, 1.0f, 0.2f, 20));
    verifyMesh(dw::PrimitiveMeshGenerator::CreateCustomPolygon(
        {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.8f, 0.0f}, {0.0f, 0.8f}, {-0.8f, 0.0f}}, 0.3f));
}

TEST_CASE("All three procedural drone classes produce valid distinct meshes", "[geometry][drones]") {
    const auto phantom  = dw::DroneMeshBuilder::Build(dw::DroneClass::Phantom);
    const auto vanguard = dw::DroneMeshBuilder::Build(dw::DroneClass::Vanguard);
    const auto titan    = dw::DroneMeshBuilder::Build(dw::DroneClass::Titan);

    REQUIRE(phantom.hull.IsValid());
    REQUIRE(phantom.core.IsValid());
    REQUIRE(phantom.thrusterRotor.IsValid());
    REQUIRE(vanguard.hull.IsValid());
    REQUIRE(vanguard.core.IsValid());
    REQUIRE(titan.hull.IsValid());
    REQUIRE(titan.core.IsValid());

    // Ensure distinct silhouettes/complexities
    REQUIRE(phantom.hull.vertices.size() != vanguard.hull.vertices.size());
    REQUIRE(vanguard.hull.vertices.size() != titan.hull.vertices.size());
}

TEST_CASE("CollisionSystem prevents wall penetration and resolves AABB/Cylinder hits", "[physics]") {
    dw::Arena arena;
    arena.LoadFromJson("config/arena_neon_foundry.json");

    glm::vec3 pos(45.0f, 15.0f, 35.0f);
    glm::vec3 vel(10.0f, 5.0f, 10.0f);
    dw::CollisionSystem::ResolveDroneWorld(pos, 1.05f, vel, arena.Bounds(),
                                           arena.StaticBoxes(), arena.StaticCylinders());
    REQUIRE(pos.x <= arena.Bounds().max.x - 1.04f);
    REQUIRE(pos.y <= arena.Bounds().max.y - 1.04f);
    REQUIRE(pos.z <= arena.Bounds().max.z - 1.04f);

    // Central reactor cylinder exclusion
    glm::vec3 rPos(1.5f, 3.0f, 0.0f);
    glm::vec3 rVel(-5.0f, 0.0f, 0.0f);
    dw::CollisionSystem::ResolveDroneWorld(rPos, 1.0f, rVel, arena.Bounds(),
                                           arena.StaticBoxes(), arena.StaticCylinders());
    REQUIRE(glm::length(glm::vec2(rPos.x, rPos.z)) >= arena.ReactorRadius() + 0.99f);

    // Swept projectile raycast hits central reactor
    const auto hit = dw::CollisionSystem::RaycastWorld({-12.0f, 4.0f, 0.0f}, {12.0f, 4.0f, 0.0f},
                                                       arena.Bounds(), arena.StaticBoxes(), arena.StaticCylinders());
    REQUIRE(hit.hit);
    REQUIRE(hit.point.x < 0.0f);
}

TEST_CASE("A* NavigationGraph finds obstacle-free paths across Neon Foundry", "[ai][nav]") {
    dw::Arena arena;
    arena.LoadFromJson("config/arena_neon_foundry.json");
    dw::NavigationGraph nav;
    nav.BuildFromArena(arena);
    REQUIRE(nav.Nodes().size() >= 40);

    const glm::vec3 blueBase(-34.0f, 2.5f, 0.0f);
    const glm::vec3 redBase(34.0f, 2.5f, 0.0f);
    const auto path = nav.FindPath(blueBase, redBase, arena);
    REQUIRE(!path.empty());
    REQUIRE(glm::length(path.back() - redBase) < 0.1f);

    glm::vec3 prev = blueBase;
    for (const auto& wp : path) {
        REQUIRE(dw::CollisionSystem::HasLineOfSight(prev, wp, arena.StaticBoxes(), arena.StaticCylinders()));
        prev = wp;
    }
}

TEST_CASE("Shield absorbs before hull, spawn protection blocks damage, and energy never goes negative", "[combat]") {
    dw::Drone drone;
    auto cfg = dw::Configuration::CreateDefaults();
    drone.Initialize(0, "TEST", dw::Team::Blue, dw::DroneClass::Vanguard, true,
                     cfg.droneClasses[1], {0.0f, 3.0f, 0.0f}, 0.0f);

    bool hitShield = false, elim = false;
    // Spawn protection (2.0s) blocks damage
    float dealt = drone.ApplyDamage(50.0f, 4, 0.5f, hitShield, elim);
    REQUIRE(dealt == Catch::Approx(0.0f));
    REQUIRE_FALSE(elim);

    // Clear spawn protection
    drone.spawnProtectionTimer = 0.0f;
    dealt = drone.ApplyDamage(40.0f, 4, 1.0f, hitShield, elim);
    REQUIRE(hitShield);
    REQUIRE_FALSE(elim);
    REQUIRE(drone.shield == Catch::Approx(20.0f));
    REQUIRE(drone.health == Catch::Approx(100.0f));

    // Overflow spills from remaining 20 shield to hull
    dealt = drone.ApplyDamage(50.0f, 4, 1.5f, hitShield, elim);
    REQUIRE(hitShield);
    REQUIRE_FALSE(elim);
    REQUIRE(drone.shield == Catch::Approx(0.0f));
    REQUIRE(drone.health == Catch::Approx(70.0f));

    // Lethal damage eliminates exactly once
    dealt = drone.ApplyDamage(120.0f, 4, 2.0f, hitShield, elim);
    REQUIRE(elim);
    REQUIRE(drone.health == Catch::Approx(0.0f));
    REQUIRE_FALSE(drone.alive);

    // Energy clamping check during prolonged boost
    drone.Respawn({0.0f, 3.0f, 0.0f}, 0.0f, 0.0f);
    drone.energy = 1.0f;
    dw::Arena arena;
    arena.LoadDefaultNeonFoundry();
    dw::DroneControlInput boostCmd;
    boostCmd.moveForward = 1.0f;
    boostCmd.boost = true;
    for (int i = 0; i < 60; ++i) {
        drone.StepPhysics(boostCmd, 1.0f / 60.0f, cfg, arena);
    }
    REQUIRE(drone.energy >= 0.0f);
}

TEST_CASE("TDM MatchManager handles scoring, zero-division safe stats, bot-only simulation, and restart", "[gameplay][tdm]") {
    REQUIRE(dw::MatchManager::SafeKD(5, 0) == Catch::Approx(5.0f));
    REQUIRE(dw::MatchManager::SafeAccuracyPercent(0, 0) == Catch::Approx(0.0f));
    REQUIRE(dw::MatchManager::SafeAccuracyPercent(25, 100) == Catch::Approx(25.0f));

    auto cfg = dw::Configuration::CreateDefaults();
    cfg.match.botOnlyMode = true;
    cfg.match.durationSeconds = 20.0f;
    cfg.match.scoreLimit = 5;

    dw::MatchManager match;
    match.StartMatch(cfg, "config/arena_neon_foundry.json");
    REQUIRE(match.Drones().size() == 8);

    // Simulate 45 seconds of autonomous 4v4 bot combat at 60Hz and verify real combat occurs
    cfg.match.durationSeconds = 45.0f;
    cfg.match.scoreLimit = 10;
    match.StartMatch(cfg, "config/arena_neon_foundry.json");
    int totalShotsFired = 0;
    float totalDamage = 0.0f;
    for (int step = 0; step < 2700; ++step) {
        if (match.IsMatchFinished()) break;
        match.UpdatePlaying(1.0f / 60.0f, dw::DroneControlInput{}, 0.0f, 0.0f, dw::EmitterType::Pulse);
        for (const auto& d : match.Drones()) {
            REQUIRE(std::isfinite(d.position.x));
            REQUIRE(std::isfinite(d.position.y));
            REQUIRE(std::isfinite(d.position.z));
            REQUIRE(d.energy >= 0.0f);
            REQUIRE(d.health >= 0.0f);
        }
    }
    for (const auto& d : match.Drones()) {
        totalShotsFired += d.shotsFired;
        totalDamage += d.damageDealt;
    }
    REQUIRE(totalShotsFired > 20);
    REQUIRE(totalDamage > 0.0f);
    REQUIRE((match.BlueScore() + match.RedScore()) >= 1);

    // Restart cleanly resets scores and time
    match.StartMatch(cfg, "config/arena_neon_foundry.json");
    REQUIRE(match.BlueScore() == 0);
    REQUIRE(match.RedScore() == 0);
    REQUIRE(match.MatchTimeRemaining() == Catch::Approx(45.0f));
    REQUIRE_FALSE(match.IsMatchFinished());

    // Equal score timer expiration produces Draw (-1)
    cfg.match.durationSeconds = 0.05f;
    match.StartMatch(cfg, "config/arena_neon_foundry.json");
    for (int step = 0; step < 10; ++step) {
        match.UpdatePlaying(1.0f / 60.0f, dw::DroneControlInput{}, 0.0f, 0.0f, dw::EmitterType::Pulse);
    }
    REQUIRE(match.IsMatchFinished());
    REQUIRE(match.WinnerTeam() == -1);
}

TEST_CASE("Drone classes enforce distinct configured max speeds", "[physics][drones]") {
    auto cfg = dw::Configuration::CreateDefaults();
    dw::Arena arena;
    arena.LoadDefaultNeonFoundry();

    auto measureSpeed = [&](dw::DroneClass cls) {
        dw::Drone d;
        d.Initialize(0, "SPD", dw::Team::Blue, cls, true, cfg.droneClasses[static_cast<size_t>(cls)],
                     {-25.0f, 6.0f, 20.0f}, 0.0f);
        dw::DroneControlInput in;
        in.moveForward = 1.0f;
        for (int i = 0; i < 60; ++i) {
            d.StepPhysics(in, 1.0f / 60.0f, cfg, arena);
        }
        return glm::length(d.velocity);
    };

    const float spPhantom  = measureSpeed(dw::DroneClass::Phantom);
    const float spVanguard = measureSpeed(dw::DroneClass::Vanguard);
    const float spTitan    = measureSpeed(dw::DroneClass::Titan);
    REQUIRE(spPhantom > spVanguard);
    REQUIRE(spVanguard > spTitan);
}

TEST_CASE("OBJ ModelLoader loads reconstructed drones and arena reactor with valid tangents", "[geometry][models]") {
    const std::array<const char*, 4> paths{
        "assets/models/drones/phantom.obj",
        "assets/models/drones/vanguard.obj",
        "assets/models/drones/titan.obj",
        "assets/models/environment/central_reactor.obj"
    };

    for (const char* path : paths) {
        dw::ModelData model;
        REQUIRE(dw::ModelLoader::LoadOBJ(path, model));
        REQUIRE(model.IsValid());
        REQUIRE(model.subMeshes.size() >= 3);

        for (const auto& sm : model.subMeshes) {
            REQUIRE(sm.mesh.IsValid());
            REQUIRE(sm.mesh.indices.size() % 3 == 0);
            for (const auto& v : sm.mesh.vertices) {
                REQUIRE(glm::length(v.normal) == Catch::Approx(1.0f).margin(1e-2f));
                REQUIRE(glm::length(glm::vec3(v.tangent)) == Catch::Approx(1.0f).margin(1e-2f));
                REQUIRE(std::abs(v.tangent.w) == Catch::Approx(1.0f).margin(1e-2f));
            }
        }
    }
}

TEST_CASE("Graphics presets and extended visual settings persist correctly", "[core][graphics]") {
    dw::GraphicsSettings g;
    dw::Configuration::ApplyQualityPreset(g, dw::QualityLevel::Low);
    REQUIRE_FALSE(g.enableShadows);
    REQUIRE_FALSE(g.enableBloom);
    REQUIRE_FALSE(g.enableAO);
    REQUIRE(g.antiAliasing == dw::AntiAliasingMode::Off);

    dw::Configuration::ApplyQualityPreset(g, dw::QualityLevel::Ultra);
    REQUIRE(g.enableShadows);
    REQUIRE(g.enableBloom);
    REQUIRE(g.enableAO);
    REQUIRE(g.shadowMapSize == 2048);
    REQUIRE(g.antiAliasing == dw::AntiAliasingMode::MSAA_FXAA);

    dw::GameConfig cfg = dw::Configuration::CreateDefaults();
    cfg.graphics.graphicsQuality = dw::QualityLevel::Ultra;
    dw::Configuration::ApplyQualityPreset(cfg.graphics, dw::QualityLevel::Ultra);
    cfg.graphics.enableFog = false;
    cfg.graphics.cameraShake = false;

    const std::string tempPath = "build/test_graphics_settings.json";
    dw::Configuration loader;
    REQUIRE(loader.SaveUserSettings(tempPath, cfg));

    dw::GameConfig reloaded = dw::Configuration::CreateDefaults();
    REQUIRE(loader.LoadUserSettings(tempPath, reloaded));
    REQUIRE(reloaded.graphics.graphicsQuality == dw::QualityLevel::Ultra);
    REQUIRE(reloaded.graphics.antiAliasing == dw::AntiAliasingMode::MSAA_FXAA);
    REQUIRE_FALSE(reloaded.graphics.enableFog);
    REQUIRE_FALSE(reloaded.graphics.cameraShake);
}

TEST_CASE("ParticleSystem supports Ultra scaling and shockwave ring emissions", "[effects]") {
    dw::ParticleSystem ps;
    ps.SetQuality(dw::QualityLevel::Ultra);
    ps.EmitShockwaveRing({0.0f, 1.0f, 0.0f}, dw::Palette::EnergyViolet, 7.5f);
    ps.EmitDestruction({2.0f, 2.0f, 0.0f}, dw::Palette::ElectricCyan);
    ps.Update(1.0f / 60.0f);
    REQUIRE(ps.ActiveCount() > 80);
    REQUIRE_FALSE(ps.AdditiveInstances().empty());
    REQUIRE_FALSE(ps.AlphaInstances().empty());
}
