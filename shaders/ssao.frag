#version 330 core
in vec2 vUV;

uniform sampler2D uNormalDepthTex;
uniform sampler2D uNoiseTex;
uniform vec3 uSamples[16];
uniform mat4 uProj;
uniform mat4 uInvProj;
uniform vec2 uNoiseScale;
uniform float uRadius;
uniform float uBias;

out vec4 FragColor;

vec3 ReconstructViewPos(vec2 uv, float linearEyeDepth) {
    vec4 clip = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
    vec4 viewRay = uInvProj * clip;
    viewRay.xyz /= viewRay.w;
    // Scale ray so that -viewPos.z == linearEyeDepth
    return viewRay.xyz * (linearEyeDepth / max(-viewRay.z, 1e-4));
}

void main() {
    vec4 nd = texture(uNormalDepthTex, vUV);
    float depthZ = nd.w;
    if (depthZ <= 0.01 || depthZ > 260.0) {
        FragColor = vec4(1.0);
        return;
    }

    vec3 normal = normalize(nd.xyz * 2.0 - 1.0);
    vec3 fragPos = ReconstructViewPos(vUV, depthZ);
    vec3 randomVec = normalize(texture(uNoiseTex, vUV * uNoiseScale).xyz * 2.0 - 1.0);

    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < 16; ++i) {
        vec3 samplePos = fragPos + (TBN * uSamples[i]) * uRadius;
        vec4 offset = uProj * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        offset.xy = offset.xy * 0.5 + 0.5;
        if (offset.x < 0.0 || offset.x > 1.0 || offset.y < 0.0 || offset.y > 1.0) {
            continue;
        }
        float sampleDepth = texture(uNormalDepthTex, offset.xy).w;
        if (sampleDepth <= 0.01) continue;
        float rangeCheck = smoothstep(0.0, 1.0, uRadius / max(abs(depthZ - sampleDepth), 0.001));
        float sampleViewZ = -samplePos.z;
        occlusion += ((sampleDepth + uBias < sampleViewZ) ? 1.0 : 0.0) * rangeCheck;
    }

    float ao = 1.0 - (occlusion / 16.0);
    ao = pow(clamp(ao, 0.0, 1.0), 1.35);
    FragColor = vec4(ao, ao, ao, 1.0);
}
