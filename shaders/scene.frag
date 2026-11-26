#version 330 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vColorMask;
in vec4 vLightSpacePos;

uniform vec3 uCameraPos;

// Material
uniform vec3 uAlbedo;
uniform vec3 uSpecular;
uniform float uShininess;
uniform float uMetallic;
uniform vec3 uEmissiveColor;
uniform float uEmissiveStrength;
uniform float uAlpha;
uniform float uGridScale;
uniform float uPanelStrength;
uniform float uDamageFlash;

// Directional Light & Ambient
uniform vec3 uDirLightDir;
uniform vec3 uDirLightColor;
uniform float uDirLightIntensity;
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;

// Point Lights
#define MAX_POINT_LIGHTS 8
uniform int uNumPointLights;
uniform vec3 uPointPos[MAX_POINT_LIGHTS];
uniform vec3 uPointColor[MAX_POINT_LIGHTS];
uniform float uPointIntensity[MAX_POINT_LIGHTS];
uniform float uPointRadius[MAX_POINT_LIGHTS];

// Shadows & Fog
uniform sampler2D uShadowMap;
uniform int uEnableShadows;
uniform vec3 uFogColor;
uniform float uFogDensity;

out vec4 FragColor;

float ComputeShadow(vec4 lightPos, vec3 N, vec3 L) {
    if (uEnableShadows == 0) return 0.0;
    vec3 projCoords = lightPos.xyz / lightPos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 0.0;
    }
    float bias = max(0.0025 * (1.0 - dot(N, L)), 0.0007);
    vec2 texelSize = 1.0 / textureSize(uShadowMap, 0);
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);

    // Procedural metallic panel lines & floor grid variation
    vec3 baseColor = uAlbedo * vColorMask;
    float emissiveBoost = 0.0;
    if (uGridScale > 0.0) {
        vec2 coord = vWorldPos.xz * uGridScale;
        vec2 f = abs(fract(coord - 0.5) - 0.5) / fwidth(coord + vec2(1e-4));
        float line = 1.0 - min(min(f.x, f.y), 1.0);
        // Subtle major grid every 4 cells
        vec2 majorCoord = vWorldPos.xz * (uGridScale * 0.25);
        vec2 fm = abs(fract(majorCoord - 0.5) - 0.5) / fwidth(majorCoord + vec2(1e-4));
        float majorLine = 1.0 - min(min(fm.x, fm.y), 1.0);
        baseColor = mix(baseColor, baseColor * 0.65, line * 0.45);
        emissiveBoost += majorLine * 0.22;
    } else if (uPanelStrength > 0.0) {
        vec2 p = abs(fract(vUV * 3.0 - 0.5) - 0.5);
        float seam = smoothstep(0.46, 0.49, max(p.x, p.y));
        baseColor = mix(baseColor, baseColor * 0.62, seam * uPanelStrength);
    }

    // Hemisphere ambient
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(uGroundAmbient, uSkyAmbient, hemi) * baseColor;

    // Directional key light (Blinn-Phong)
    vec3 L = normalize(-uDirLightDir);
    vec3 H = normalize(L + V);
    float NdotL = max(dot(N, L), 0.0);
    float specFactor = (NdotL > 0.0) ? pow(max(dot(N, H), 0.0), max(uShininess, 2.0)) : 0.0;
    float shadow = ComputeShadow(vLightSpacePos, N, L);
    vec3 dirContrib = (1.0 - shadow * 0.78) * uDirLightColor * uDirLightIntensity *
                      (NdotL * baseColor + specFactor * uSpecular);

    // Dynamic point lights
    vec3 pointContrib = vec3(0.0);
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointPos[i] - vWorldPos;
        float dist = length(toLight);
        if (dist < uPointRadius[i]) {
            vec3 Lp = toLight / max(dist, 0.0001);
            vec3 Hp = normalize(Lp + V);
            float att = clamp(1.0 - (dist / uPointRadius[i]), 0.0, 1.0);
            att = att * att;
            float diff = max(dot(N, Lp), 0.0);
            float sp = (diff > 0.0) ? pow(max(dot(N, Hp), 0.0), max(uShininess, 2.0)) : 0.0;
            pointContrib += uPointColor[i] * uPointIntensity[i] * att * (diff * baseColor + sp * uSpecular);
        }
    }

    // Metallic Fresnel rim highlight
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0) * uMetallic;
    vec3 rim = mix(vec3(0.15, 0.25, 0.35), uEmissiveColor + vec3(0.2), 0.35) * fresnel * 0.45;

    // Emissive + damage flash
    vec3 emissive = uEmissiveColor * (uEmissiveStrength + emissiveBoost);
    vec3 flash = vec3(1.0, 0.92, 0.95) * uDamageFlash * 1.3;

    vec3 color = ambient + dirContrib + pointContrib + rim + emissive + flash;

    // Exponential squared atmospheric fog
    float distToCam = length(uCameraPos - vWorldPos);
    float fogFactor = 1.0 - exp(-pow(distToCam * uFogDensity, 2.0));
    fogFactor = clamp(fogFactor, 0.0, 0.92);
    color = mix(color, uFogColor, fogFactor);

    FragColor = vec4(color, uAlpha);
}
