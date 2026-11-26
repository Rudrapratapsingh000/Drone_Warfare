#version 330 core

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec3 aColorMask;
layout(location = 4) in vec4 aTangent;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform mat3 uNormalMatrix;
uniform mat4 uLightSpaceMatrix;
uniform vec2 uUVTiling;

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
out vec3 vColorMask;
out vec4 vLightSpacePos;
out mat3 vTBN;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;

    vec3 N = normalize(uNormalMatrix * aNormal);
    vec3 T_raw = mat3(uModel) * aTangent.xyz;
    float tLen = length(T_raw);
    vec3 T = (tLen > 1e-5) ? (T_raw / tLen) : vec3(1.0, 0.0, 0.0);
    // Re-orthogonalize tangent against normal
    T = T - dot(T, N) * N;
    if (length(T) < 1e-4) {
        vec3 fallbackAxis = (abs(N.y) < 0.9) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        T = normalize(cross(fallbackAxis, N));
    } else {
        T = normalize(T);
    }
    vec3 B = normalize(cross(N, T)) * aTangent.w;

    vNormal = N;
    vTBN = mat3(T, B, N);
    vUV = aUV * uUVTiling;
    vColorMask = aColorMask;
    vLightSpacePos = uLightSpaceMatrix * worldPos;
    gl_Position = uProj * uView * worldPos;
}
