#pragma once

#include "core/Types.hpp"
#include "geometry/MeshData.hpp"

namespace dw {

struct DroneMeshSet {
    MeshData hull;
    MeshData core;
    MeshData thrusterRotor;
    MeshData muzzleFlash;
};

class DroneMeshBuilder {
public:
    static DroneMeshSet Build(DroneClass droneClass);
};

} // namespace dw
