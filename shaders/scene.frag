#version 330 core

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
in vec3 vColorMask;
in vec4 vLightSpacePos;
in mat3 vTBN;

uniform vec3 uCameraPos;
uniform vec2 uScreenSize;

// Material parameters & PBR textures
uniform vec3 uAlbedo;
uniform vec3 uSpecular;
uniform float uShininess;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAOStrength;
uniform float uNormalStrength;
uniform float uIBLStrength;
uniform vec3 uEmissiveColor;
uniform float uEmissiveStrength;
uniform float uAlpha;
uniform float uGridScale;
uniform float uPanelStrength;
uniform float uDamageFlash;
uniform int uAdditiveMode;

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uORMMap;      // R = AO, G = Roughness, B = Metallic
uniform sampler2D uEmissiveMap;
uniform samplerCube uEnvMap;
uniform sampler2D uSSAOMap;

// Directional Light & Ambient
uniform vec3 uDirLightDir;
uniform vec3 uDirLightColor;
uniform float uDirLightIntensity;
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;

// Point Lights
#define MAX_POINT_LIGHTS 16
uniform int uNumPointLights;
uniform vec3 uPointPos[MAX_POINT_LIGHTS];
uniform vec3 uPointColor[MAX_POINT_LIGHTS];
uniform float uPointIntensity[MAX_POINT_LIGHTS];
uniform float uPointRadius[MAX_POINT_LIGHTS];

// Shadows & Fog & AO
uniform sampler2D uShadowMap;
uniform int uEnableShadows;
uniform int uEnableAO;
uniform int uEnableFog;
uniform vec3 uFogColor;
uniform float uFogDensity;

out vec4 FragColor;

const float PI = 3.14159265359;

vec3 ToLinear(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(2.2));
}

float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 1e-6);
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) * 0.125;
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-6);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return GeometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           GeometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Karis 2014 analytic BRDF LUT approximation
vec3 EnvBRDFApprox(vec3 specularColor, float roughness, float NdotV) {
    const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
    const vec4 c1 = vec4( 1.0,  0.0425,  1.040, -0.040);
    vec4 r = roughness * c0 + c1;
    float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
    vec2 AB = vec2(-1.04, 1.04) * a004 + r.zw;
    return specularColor * AB.x + AB.y;
}

float ComputeShadow(vec4 lightPos, vec3 N, vec3 L) {
    if (uEnableShadows == 0) return 0.0;
    vec3 projCoords = lightPos.xyz / lightPos.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 0.0;
    }
    float bias = max(0.0022 * (1.0 - dot(N, L)), 0.00055);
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

vec3 EvalLightPBR(vec3 L, vec3 radiance, vec3 N, vec3 V, float NdotV,
                  vec3 albedo, float metallic, float roughness, vec3 F0) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return vec3(0.0);

    vec3 H = normalize(V + L);
    float NDF = DistributionGGX(N, H, roughness);
    float G   = GeometrySmith(N, V, L, roughness);
    vec3  F   = FresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 specular = (NDF * G * F) / max(4.0 * NdotV * NdotL, 0.001);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

void main() {
    vec3 V = normalize(uCameraPos - vWorldPos);

    // Volumetric / additive halo mode (skylight shafts, reactor beam, thruster plumes)
    if (uAdditiveMode != 0) {
        vec3 Ngeom = normalize(vNormal);
        float edgeFade = pow(clamp(abs(dot(Ngeom, V)), 0.0, 1.0), 1.35);
        vec3 em = ToLinear(max(uEmissiveColor, uAlbedo)) * max(uEmissiveStrength, 1.0);
        float distFade = 1.0 - smoothstep(45.0, 95.0, length(uCameraPos - vWorldPos));
        FragColor = vec4(em * edgeFade * distFade, clamp(uAlpha * edgeFade, 0.0, 1.0));
        return;
    }

    // 1. Sample PBR texture maps
    vec3 texAlbedo = texture(uAlbedoMap, vUV).rgb;
    vec3 texNormal = texture(uNormalMap, vUV).xyz * 2.0 - 1.0;
    texNormal.xy *= uNormalStrength;
    texNormal = normalize(texNormal);
    vec3 N = normalize(vTBN * texNormal);
    if (!gl_FrontFacing) N = -N;

    vec3 orm = texture(uORMMap, vUV).rgb;
    float ao        = mix(1.0, orm.r, uAOStrength);
    float roughness = clamp(orm.g * uRoughness, 0.06, 0.98);
    float metallic  = clamp(orm.b * uMetallic, 0.0, 1.0);
    vec3 texEmissive = texture(uEmissiveMap, vUV).rgb;

    vec3 baseAlbedo = texAlbedo * ToLinear(uAlbedo * vColorMask);
    float proceduralEmissive = 0.0;

    if (uGridScale > 0.0) {
        vec2 coord = vWorldPos.xz * (uGridScale * 0.5);
        vec2 fm = abs(fract(coord - 0.5) - 0.5) / fwidth(coord + vec2(1e-4));
        float majorLine = 1.0 - min(min(fm.x, fm.y), 1.0);
        proceduralEmissive += majorLine * 0.08;
    } else if (uPanelStrength > 0.0) {
        vec2 p = abs(fract(vUV * 3.0 - 0.5) - 0.5);
        float seam = smoothstep(0.46, 0.49, max(p.x, p.y));
        baseAlbedo = mix(baseAlbedo, baseAlbedo * 0.65, seam * uPanelStrength);
    }

    float screenAO = 1.0;
    if (uEnableAO != 0 && uScreenSize.x > 1.0 && uScreenSize.y > 1.0) {
        vec2 screenUV = gl_FragCoord.xy / uScreenSize;
        screenAO = texture(uSSAOMap, screenUV).r;
    }
    float totalAO = clamp(ao * screenAO, 0.12, 1.0);

    float NdotV = max(dot(N, V), 0.001);
    vec3 F0 = mix(vec3(0.04), baseAlbedo, metallic);

    // 2. Direct Lighting (Cook-Torrance GGX)
    vec3 Lo = vec3(0.0);

    // Directional key light
    vec3 Ldir = normalize(-uDirLightDir);
    float shadow = ComputeShadow(vLightSpacePos, N, Ldir);
    vec3 dirRadiance = ToLinear(uDirLightColor) * (uDirLightIntensity * 2.15);
    Lo += (1.0 - shadow * 0.84) * EvalLightPBR(Ldir, dirRadiance, N, V, NdotV, baseAlbedo, metallic, roughness, F0);

    // Dynamic point lights (reactor + base lights + thruster/weapon flashes)
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointPos[i] - vWorldPos;
        float dist = length(toLight);
        float radius = max(uPointRadius[i], 0.1);
        if (dist < radius) {
            vec3 Lp = toLight / max(dist, 0.0001);
            float ratio = dist / radius;
            float window = clamp(1.0 - ratio * ratio, 0.0, 1.0);
            float att = (window * window) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
            vec3 rad = ToLinear(uPointColor[i]) * (uPointIntensity[i] * 5.5) * att;
            Lo += EvalLightPBR(Lp, rad, N, V, NdotV, baseAlbedo, metallic, roughness, F0);
        }
    }

    // 3. Procedural Cubemap IBL + Hemisphere bounce
    vec3 R = reflect(-V, N);
    vec3 F_ibl = FresnelSchlickRoughness(NdotV, F0, roughness);
    vec3 kD_ibl = (vec3(1.0) - F_ibl) * (1.0 - metallic);

    vec3 irradiance = textureLod(uEnvMap, N, 5.5).rgb * 2.2;
    vec3 prefiltered = textureLod(uEnvMap, R, roughness * 6.0).rgb * 2.2;
    vec3 brdfSpec = EnvBRDFApprox(F_ibl, roughness, NdotV);

    float hemi = N.y * 0.5 + 0.5;
    vec3 hemiBounce = mix(ToLinear(uGroundAmbient), ToLinear(uSkyAmbient), hemi) * 1.45;
    vec3 diffuseIBL = (irradiance * 0.45 + hemiBounce) * baseAlbedo * kD_ibl;
    vec3 specularIBL = prefiltered * brdfSpec * uIBLStrength;
    vec3 ambient = (diffuseIBL + specularIBL) * totalAO;

    // 4. Emissive maps & dynamic core/damage flash
    vec3 emissive = texEmissive * 2.2 +
                    ToLinear(uEmissiveColor) * (uEmissiveStrength + proceduralEmissive);
    vec3 flash = vec3(1.4, 1.25, 1.35) * uDamageFlash;

    vec3 color = ambient + Lo + emissive + flash;

    // 5. Exponential squared atmospheric fog
    if (uEnableFog != 0 && uFogDensity > 0.0001) {
        float distToCam = length(uCameraPos - vWorldPos);
        float fogFactor = 1.0 - exp(-pow(distToCam * uFogDensity, 2.0));
        fogFactor = clamp(fogFactor, 0.0, 0.90);
        color = mix(color, ToLinear(uFogColor), fogFactor);
    }

    FragColor = vec4(color, uAlpha);
}
