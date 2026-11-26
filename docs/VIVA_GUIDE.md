# Computer Graphics Viva Guide — DRONE WARFARE: Battle for the Core

This guide documents the computer graphics mathematics, rendering pipeline, and procedural algorithms implemented in **DRONE WARFARE — Battle for the Core**, along with exact source references and viva preparation questions.

---

## 1. Core Computer Graphics Concepts & Source Mapping

| Concept | Mathematical / Algorithmic Summary | Implementation Reference |
|---|---|---|
| **Homogeneous Coordinates & 3D Transformations** | 4x4 matrices in $\mathbb{R}^4$ combine Translation $T$, Rotation $R_y R_x R_z$, and Scale $S$ as $M = T \cdot R \cdot S$. | `src/entities/Drone.cpp` (`RenderWorldMatrix`), `src/geometry/DroneMeshBuilder.cpp` (`TRS`) |
| **Hierarchical Modelling** | Each drone mounts animated sub-parts (hull, pulsating core, rotating left/right thruster rotors, muzzle flash, shield dome) relative to the parent chassis world matrix $M_{\text{child}} = M_{\text{parent}} \cdot M_{\text{local}}$. | `src/entities/DroneRenderer.cpp` (`RenderDrone`) |
| **Viewing & Projection** | Right-handed View matrix via `glm::lookAt(eye, target, up)`; Perspective projection `glm::perspective(fov, aspect, near, far)` for 3D scene; Orthographic `glm::ortho(0, w, h, 0)` for 2D UI & shadow frustum. | `src/renderer/Camera.cpp`, `src/renderer/Renderer.cpp`, `src/ui/UIRenderer.cpp` |
| **Normal Matrix Transformation** | Normals under non-uniform scaling require $N_{\text{world}} = (M^{-1})^T N_{\text{local}}$ to preserve perpendicularity to tangent planes. | `src/geometry/MeshData.hpp` (`glm::inverseTranspose`), `shaders/scene.vert` (`uNormalMatrix`) |
| **Z-Buffering & Hidden Surface Removal** | Hardware depth buffer (`GLUT_DEPTH`, `GL_DEPTH_TEST`, `GL_LESS`), plus `glDepthMask(GL_FALSE)` during transparent shield and particle passes. | `src/platform/Window.cpp`, `src/renderer/Renderer.cpp` |
| **Back-Face Culling** | Counter-clockwise front winding (`GL_CCW`) with `glEnable(GL_CULL_FACE)` / `GL_BACK`; temporarily flipped to `GL_FRONT` during directional shadow pass to reduce peter-panning. | `src/renderer/Renderer.cpp` (`RenderShadowPass`, `Initialize`) |
| **Physically Based Rendering (Cook-Torrance GGX)** | Specular microfacet BRDF $f_s = \frac{D G F}{4 (N \cdot V)(N \cdot L)}$ with GGX normal distribution, Smith masking-shadowing, and Schlick Fresnel using linear albedo, metallic, and roughness textures plus up to 16 dynamic point lights. | `shaders/scene.frag` (`EvalLightPBR`, `DistributionGGX`, `GeometrySmith`) |
| **Tangent-Space Normal Mapping (TBN)** | Computes per-triangle tangent and bitangent directions (`ComputeTangents`) and orthogonalizes $T, B, N$ per fragment in the vertex shader to perturb flat/smooth geometry normals cleanly without dense tessellation. | `include/geometry/MeshData.hpp`, `shaders/scene.vert` (`vTBN`) |
| **Procedural Cubemap IBL** | Synthesizes a 6-face mipmapped environment cubemap sampling overhead cyan skylights and warm amber bounce light for mip-selected specular metallic reflections (`textureLod`). | `src/renderer/Texture.cpp` (`Cubemap`), `shaders/scene.frag` |
| **Screen-Space Ambient Occlusion (SSAO)** | Half-resolution view-space normal/linear-depth G-buffer pass (`gbuffer.frag`), 16-sample tangent-oriented hemisphere kernel (`ssao.frag`), and depth-aware bilateral filter (`ssao_blur.frag`). | `src/renderer/Renderer.cpp` (`RenderSSAOPass`), `shaders/ssao*.frag` |
| **Hard-Surface Asset Pipeline & Loader** | Offline Python generators (`tools/generate_models.py`, `tools/generate_textures.py`) emit Wavefront `.obj` + 1024px/2048px PBR texture maps packed into R=AO, G=Roughness, B=Metallic (`CreatePackedORM`) loaded via `ModelLoader`. | `src/geometry/ModelLoader.cpp`, `src/renderer/ResourceManager.cpp` |
| **Hexagonal SDF & Holographic Shaders** | Signed-distance hexagonal honeycomb grid shader on additive Fresnel energy domes (`shield.frag`), volumetric additive light shafts, and instanced linear HDR particle plumes. | `shaders/shield.frag`, `shaders/particle.frag` |
| **Shadow Mapping, HDR Bloom, ACES & FXAA** | 2048x2048 3x3 PCF shadow map + RGBA16F scene FBO (with optional 4x MSAA) + soft-knee bloom ping-pong + ACES filmic tone mapping + inline FXAA edge smoothing + gamma 2.2 encoding. | `src/renderer/Renderer.cpp`, `shaders/post_composite.frag` |
| **Alpha & Additive Blending** | UI, smoke, and translucent reactor glass use standard alpha blending (`GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA`); energy shields, sparks, light shafts, and thruster plumes use additive glow (`GL_SRC_ALPHA, GL_ONE`). | `src/renderer/Renderer.cpp`, `src/ui/UIRenderer.cpp` |
| **Animation Interpolation & Simulation Separation** | Authoritative physics runs at fixed `1/60s` (`Time::FixedStep`), while sinusoidal hover bobbing, camera shake, banking smoothing $v += (target - v)(1 - e^{-kt})$, and particle interpolation run visually without altering hitboxes. | `src/entities/Drone.cpp`, `src/core/Application.cpp` |
| **Instanced Particle System** | Fixed `4096`-slot ring-buffer pool rendered in 2 instanced draw calls (`glDrawArraysInstanced` with `glVertexAttribDivisor`) aligned to camera `Right` and `Up` vectors. | `include/effects/ParticleSystem.hpp`, `shaders/particle.vert`, `src/renderer/Renderer.cpp` |
| **Frustum Culling** | Extracts 6 normalized clip planes from $P \cdot V$ and tests bounding spheres (`Frustum::SphereVisible`) before submitting draw calls. | `src/renderer/Camera.cpp`, `src/renderer/Renderer.cpp` |
| **Double Buffering & VAO/VBO/EBO RAII** | `GLUT_DOUBLE` prevents tearing; `Mesh`, `Shader`, and `UIRenderer` wrap OpenGL object handles in RAII move-only classes. | `src/renderer/Mesh.cpp`, `src/renderer/Shader.cpp` |
| **Collision Detection & Swept Raycasting** | Sphere-vs-AABB, Sphere-vs-Cylinder, and continuous swept segment-vs-AABB/Cylinder/Sphere tests prevent tunneling of fast pulse bolts and camera clipping. | `src/physics/CollisionSystem.cpp` |

---

## 2. Likely Viva Questions & Model Answers

1. **Why do we transform surface normals by the inverse transpose of the upper-left 3x3 model matrix instead of the model matrix itself?**
   - If a mesh is scaled non-uniformly (e.g., stretching a unit cuboid into a long barrier), multiplying normal vectors by $M$ skews them away from perpendicularity to the surface. Since $N^T T = 0$ must hold after transformation $(N')^T (M T) = 0$, solving gives $N' = (M^{-1})^T N$.

2. **What is the difference between Phong and Blinn-Phong specular reflection?**
   - Phong computes $R = \text{reflect}(-L, N)$ and takes $(\max(R \cdot V, 0))^n$, which drops off abruptly or produces artifacts when the angle between $R$ and $V$ exceeds $90^\circ$. Blinn-Phong replaces $R \cdot V$ with $N \cdot H$ where $H = \frac{L + V}{\|L + V\|}$, which is faster to compute and behaves smoothly at grazing angles.

3. **How do you prevent fast-moving projectiles from tunneling through thin walls or drones?**
   - Instead of testing only the projectile's discrete point at the end of a tick, `CollisionSystem::RaycastWorld` and `IntersectSegmentSphere` test the continuous line segment $[\text{prevPosition}, \text{position}]$ swept over $\Delta t$, picking the smallest hit parameter $t \in [0, 1]$.

4. **How is the third-person camera prevented from clipping inside arena walls?**
   - Every frame, `Application::UpdateCamera` casts a ray segment from the drone's center to the ideal chase camera offset. If `CollisionSystem::RaycastWorld` hits geometry at parameter $t < 1$, the camera pulls forward to $t - 0.08$.

5. **Why separate `Drone::UpdateVisualAnimation` from authoritative physics?**
   - Hover bobbing and strafe banking should feel fluid and expressive without causing the drone's hitbox to jitter up and down against ceilings or miss shots when banking. Authoritative collision uses the un-bobbed `position` and `stats.collisionRadius`.

6. **How does the procedural grid floor avoid aliasing (shimmering) at grazing distances?**
   - In `shaders/scene.frag`, the grid line thickness is normalized by `fwidth(coord)` (the screen-space partial derivative $|\partial/\partial x| + |\partial/\partial y|$), keeping grid lines ~1 pixel wide regardless of distance.

7. **How does instanced particle rendering improve FPS compared to issuing one draw call per particle?**
   - Instead of calling `glDrawElements` 2,000 times per frame, all active particles are packed into a dynamic instance buffer updated via one `glBufferSubData` call and rendered in two `glDrawArraysInstanced` calls (one alpha pass, one additive pass).

8. **How does the AI avoid seeing through walls or getting stuck?**
   - Perception runs `CollisionSystem::HasLineOfSight` before targeting, and movement uses 3D A* pathfinding over a pre-validated `NavigationGraph` combined with string-pulling smoothing and a stuck-recovery timer.
