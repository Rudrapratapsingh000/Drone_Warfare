#include "geometry/DroneMeshBuilder.hpp"
#include "geometry/PrimitiveMeshGenerator.hpp"

#include <glm/gtc/matrix_transform.hpp>

namespace dw {

namespace {

glm::mat4 TRS(const glm::vec3& t, const glm::vec3& eulerRad = glm::vec3(0.0f),
              const glm::vec3& s = glm::vec3(1.0f)) {
    glm::mat4 m = glm::translate(glm::mat4(1.0f), t);
    if (eulerRad.y != 0.0f) m = glm::rotate(m, eulerRad.y, {0, 1, 0});
    if (eulerRad.x != 0.0f) m = glm::rotate(m, eulerRad.x, {1, 0, 0});
    if (eulerRad.z != 0.0f) m = glm::rotate(m, eulerRad.z, {0, 0, 1});
    m = glm::scale(m, s);
    return m;
}

MeshData BuildThrusterRotorMesh(float radius, int blades) {
    MeshData m;
    m.Append(PrimitiveMeshGenerator::CreateCylinder(radius * 0.25f, radius * 0.25f, 0.08f, 12, true),
             glm::mat4(1.0f), {0.85f, 0.90f, 1.0f});
    const auto blade = PrimitiveMeshGenerator::CreateCuboid({radius * 0.42f, 0.015f, radius * 0.14f});
    for (int i = 0; i < blades; ++i) {
        const float ang = static_cast<float>(i) / static_cast<float>(blades) * glm::two_pi<float>();
        glm::mat4 bMat = glm::rotate(glm::mat4(1.0f), ang, {0, 1, 0});
        bMat = glm::translate(bMat, {radius * 0.5f, 0.0f, 0.0f});
        bMat = glm::rotate(bMat, 0.28f, {1, 0, 0});
        m.Append(blade, bMat, {1.15f, 1.25f, 1.35f});
    }
    return m;
}

DroneMeshSet BuildPhantom() {
    DroneMeshSet set;
    const glm::vec3 darkMetal(0.55f, 0.62f, 0.72f);
    const glm::vec3 armor(1.0f, 1.0f, 1.0f);
    const glm::vec3 lightTrim(1.40f, 1.50f, 1.65f);

    // Streamlined dart central hull (-Z is forward)
    const std::vector<glm::vec2> fuselagePts{
        { 0.00f, -1.15f},
        { 0.34f, -0.30f},
        { 0.30f,  0.65f},
        { 0.00f,  0.92f},
        {-0.30f,  0.65f},
        {-0.34f, -0.30f}
    };
    set.hull.Append(PrimitiveMeshGenerator::CreateCustomPolygon(fuselagePts, 0.26f),
                    TRS({0.0f, 0.0f, 0.0f}), armor);
    // Upper canopy ridge
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.20f, 0.10f, 0.55f}, 0.05f),
                    TRS({0.0f, 0.17f, -0.05f}), lightTrim);

    // Swept narrow delta wings (left & right)
    const std::vector<glm::vec2> wingR{
        {0.26f, -0.30f}, {1.38f, 0.42f}, {1.26f, 0.62f}, {0.26f, 0.32f}
    };
    const std::vector<glm::vec2> wingL{
        {-0.26f, -0.30f}, {-0.26f, 0.32f}, {-1.26f, 0.62f}, {-1.38f, 0.42f}
    };
    set.hull.Append(PrimitiveMeshGenerator::CreateCustomPolygon(wingR, 0.07f),
                    TRS({0.0f, 0.0f, 0.0f}), armor);
    set.hull.Append(PrimitiveMeshGenerator::CreateCustomPolygon(wingL, 0.07f),
                    TRS({0.0f, 0.0f, 0.0f}), armor);

    // Dorsal vertical stabilizer fin
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.03f, 0.22f, 0.32f}, 0.015f),
                    TRS({0.0f, 0.28f, 0.48f}, {-0.35f, 0.0f, 0.0f}), darkMetal);

    // Two lightweight side ducted thrusters
    const auto smallTorus = PrimitiveMeshGenerator::CreateTorus(0.24f, 0.045f, 20, 10);
    set.hull.Append(smallTorus, TRS({-0.68f, -0.02f, 0.22f}), lightTrim);
    set.hull.Append(smallTorus, TRS({ 0.68f, -0.02f, 0.22f}), lightTrim);

    // Rear propulsion nozzle
    set.hull.Append(PrimitiveMeshGenerator::CreateCone(0.16f, 0.30f, 16, true),
                    TRS({0.0f, 0.0f, 0.92f}, {-glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Forward twin sleek pulse emitters
    const auto emitter = PrimitiveMeshGenerator::CreateCapsule(0.045f, 0.34f, 10, 4);
    set.hull.Append(emitter, TRS({-0.22f, -0.06f, -0.78f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);
    set.hull.Append(emitter, TRS({ 0.22f, -0.06f, -0.78f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Core: compact central sphere + thruster core rings + rear glow
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.16f, 16, 12),
                    TRS({0.0f, 0.02f, 0.0f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.08f, 10, 8),
                    TRS({0.0f, 0.0f, 0.96f}));
    set.core.Append(PrimitiveMeshGenerator::CreateCuboid({0.025f, 0.025f, 0.28f}),
                    TRS({-0.85f, 0.04f, 0.22f}, {0.0f, -0.45f, 0.0f}));
    set.core.Append(PrimitiveMeshGenerator::CreateCuboid({0.025f, 0.025f, 0.28f}),
                    TRS({ 0.85f, 0.04f, 0.22f}, {0.0f,  0.45f, 0.0f}));

    set.thrusterRotor = BuildThrusterRotorMesh(0.20f, 3);
    set.muzzleFlash = PrimitiveMeshGenerator::CreateUVSphere(0.10f, 10, 8);
    return set;
}

DroneMeshSet BuildVanguard() {
    DroneMeshSet set;
    const glm::vec3 darkMetal(0.55f, 0.62f, 0.72f);
    const glm::vec3 armor(1.0f, 1.0f, 1.0f);
    const glm::vec3 lightTrim(1.42f, 1.52f, 1.66f);

    // Hexagonal armored central body
    const std::vector<glm::vec2> hexHull{
        { 0.00f, -0.92f},
        { 0.64f, -0.44f},
        { 0.64f,  0.44f},
        { 0.00f,  0.88f},
        {-0.64f,  0.44f},
        {-0.64f, -0.44f}
    };
    set.hull.Append(PrimitiveMeshGenerator::CreateCustomPolygon(hexHull, 0.34f),
                    TRS({0.0f, 0.0f, 0.0f}), armor);
    // Layered steel upper armor carapace + core ring frame
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.44f, 0.12f, 0.54f}, 0.07f),
                    TRS({0.0f, 0.20f, 0.04f}), lightTrim);
    set.hull.Append(PrimitiveMeshGenerator::CreateCircularRing(0.24f, 0.36f, 0.12f, 24),
                    TRS({0.0f, 0.26f, -0.06f}), darkMetal);

    // Symmetrical mechanical wings with strut arms
    const auto wing = PrimitiveMeshGenerator::CreateBevelledPanel({0.55f, 0.05f, 0.28f}, 0.03f);
    set.hull.Append(wing, TRS({-0.88f, 0.02f, 0.04f}, {0.0f, 0.14f, 0.06f}), armor);
    set.hull.Append(wing, TRS({ 0.88f, 0.02f, 0.04f}, {0.0f,-0.14f,-0.06f}), armor);

    // Two prominent side hover thrusters (torus shrouds)
    const auto shroud = PrimitiveMeshGenerator::CreateTorus(0.36f, 0.07f, 24, 12);
    set.hull.Append(shroud, TRS({-1.12f, 0.02f, 0.08f}), lightTrim);
    set.hull.Append(shroud, TRS({ 1.12f, 0.02f, 0.08f}), lightTrim);

    // Dual angled stabilizer fins
    const auto fin = PrimitiveMeshGenerator::CreateBevelledPanel({0.04f, 0.24f, 0.22f}, 0.02f);
    set.hull.Append(fin, TRS({-0.36f, 0.32f, 0.44f}, {-0.25f, 0.0f, 0.30f}), darkMetal);
    set.hull.Append(fin, TRS({ 0.36f, 0.32f, 0.44f}, {-0.25f, 0.0f,-0.30f}), darkMetal);

    // Rear dual thrusters
    const auto rearNozzle = PrimitiveMeshGenerator::CreateCylinder(0.15f, 0.10f, 0.28f, 16, true);
    set.hull.Append(rearNozzle, TRS({-0.28f, -0.02f, 0.78f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);
    set.hull.Append(rearNozzle, TRS({ 0.28f, -0.02f, 0.78f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Forward emitter pods
    const auto pod = PrimitiveMeshGenerator::CreateCapsule(0.065f, 0.36f, 12, 4);
    set.hull.Append(pod, TRS({-0.42f, -0.08f, -0.68f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);
    set.hull.Append(pod, TRS({ 0.42f, -0.08f, -0.68f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Large circular glowing energy core + forward sensor eye + rear exhaust glow
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.24f, 20, 14),
                    TRS({0.0f, 0.16f, -0.06f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.65f, 1.0f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.11f, 12, 10),
                    TRS({0.0f, 0.0f, -0.90f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.09f, 10, 8),
                    TRS({-0.28f, -0.02f, 0.90f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.09f, 10, 8),
                    TRS({ 0.28f, -0.02f, 0.90f}));

    set.thrusterRotor = BuildThrusterRotorMesh(0.29f, 4);
    set.muzzleFlash = PrimitiveMeshGenerator::CreateUVSphere(0.12f, 10, 8);
    return set;
}

DroneMeshSet BuildTitan() {
    DroneMeshSet set;
    const glm::vec3 darkMetal(0.50f, 0.56f, 0.65f);
    const glm::vec3 armor(1.0f, 1.0f, 1.0f);
    const glm::vec3 lightTrim(1.38f, 1.46f, 1.58f);

    // Broad reinforced octagonal chassis
    const std::vector<glm::vec2> heavyHull{
        {-0.55f, -1.05f}, { 0.55f, -1.05f},
        { 0.92f, -0.45f}, { 0.92f,  0.55f},
        { 0.60f,  1.02f}, {-0.60f,  1.02f},
        {-0.92f,  0.55f}, {-0.92f, -0.45f}
    };
    set.hull.Append(PrimitiveMeshGenerator::CreateCustomPolygon(heavyHull, 0.52f),
                    TRS({0.0f, 0.0f, 0.0f}), armor);

    // Thick layered armor shoulder & dorsal plates
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.74f, 0.16f, 0.72f}, 0.09f),
                    TRS({0.0f, 0.30f, 0.08f}), lightTrim);
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.28f, 0.12f, 0.42f}, 0.05f),
                    TRS({-0.56f, 0.28f, -0.22f}, {0.0f, 0.0f, 0.12f}), darkMetal);
    set.hull.Append(PrimitiveMeshGenerator::CreateBevelledPanel({0.28f, 0.12f, 0.42f}, 0.05f),
                    TRS({ 0.56f, 0.28f, -0.22f}, {0.0f, 0.0f,-0.12f}), darkMetal);

    // Heavy armored side turbine sponsons
    const auto sponson = PrimitiveMeshGenerator::CreateBevelledPanel({0.34f, 0.18f, 0.52f}, 0.06f);
    set.hull.Append(sponson, TRS({-1.30f, -0.02f, 0.08f}), armor);
    set.hull.Append(sponson, TRS({ 1.30f, -0.02f, 0.08f}), armor);

    const auto heavyShroud = PrimitiveMeshGenerator::CreateTorus(0.40f, 0.09f, 24, 12);
    set.hull.Append(heavyShroud, TRS({-1.36f, -0.02f, 0.08f}), lightTrim);
    set.hull.Append(heavyShroud, TRS({ 1.36f, -0.02f, 0.08f}), lightTrim);

    // Twin heavy cannon barrels
    const auto barrel = PrimitiveMeshGenerator::CreateCylinder(0.10f, 0.085f, 0.75f, 14, true);
    set.hull.Append(barrel, TRS({-0.56f, -0.14f, -0.95f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);
    set.hull.Append(barrel, TRS({ 0.56f, -0.14f, -0.95f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Oversized rear propulsion units
    const auto bigNozzle = PrimitiveMeshGenerator::CreateCylinder(0.24f, 0.16f, 0.42f, 16, true);
    set.hull.Append(bigNozzle, TRS({-0.42f, 0.0f, 1.05f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);
    set.hull.Append(bigNozzle, TRS({ 0.42f, 0.0f, 1.05f}, {glm::half_pi<float>(), 0.0f, 0.0f}), darkMetal);

    // Multiple glowing energy indicators + central armored core
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.26f, 20, 14),
                    TRS({0.0f, 0.36f, 0.04f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.55f, 1.0f}));
    const auto strip = PrimitiveMeshGenerator::CreateCuboid({0.07f, 0.04f, 0.36f});
    set.core.Append(strip, TRS({-0.62f, 0.41f, 0.10f}));
    set.core.Append(strip, TRS({ 0.62f, 0.41f, 0.10f}));
    set.core.Append(PrimitiveMeshGenerator::CreateCuboid({0.34f, 0.07f, 0.06f}), TRS({0.0f, 0.04f, -1.06f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.14f, 12, 8), TRS({-0.42f, 0.0f, 1.24f}));
    set.core.Append(PrimitiveMeshGenerator::CreateUVSphere(0.14f, 12, 8), TRS({ 0.42f, 0.0f, 1.24f}));

    set.thrusterRotor = BuildThrusterRotorMesh(0.32f, 6);
    set.muzzleFlash = PrimitiveMeshGenerator::CreateUVSphere(0.16f, 10, 8);
    return set;
}

} // namespace

DroneMeshSet DroneMeshBuilder::Build(DroneClass droneClass) {
    switch (droneClass) {
        case DroneClass::Phantom:  return BuildPhantom();
        case DroneClass::Vanguard: return BuildVanguard();
        case DroneClass::Titan:    return BuildTitan();
    }
    return BuildVanguard();
}

} // namespace dw
