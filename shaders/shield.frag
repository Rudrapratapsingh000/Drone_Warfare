#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

uniform vec3 uCameraPos;
uniform vec3 uColor;
uniform float uTime;
uniform float uOpacity;
uniform float uHitPulse;

out vec4 FragColor;

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);
    float fresnel = pow(1.0 - abs(dot(N, V)), 2.2);

    // Procedural hexagonal energy lattice pattern from UVs
    vec2 p = vUV * vec2(18.0, 9.0);
    p.x += step(1.0, mod(p.y, 2.0)) * 0.5;
    vec2 f = abs(fract(p) - 0.5);
    float hexLine = smoothstep(0.42, 0.48, max(f.x, f.y));

    float scan = 0.7 + 0.3 * sin(vUV.y * 24.0 - uTime * 5.0);
    float alpha = (0.14 + fresnel * 0.68 + hexLine * 0.25 + uHitPulse * 0.35) * uOpacity;
    vec3 col = uColor * (1.0 + fresnel * 0.8 + uHitPulse * 1.4) * scan;

    FragColor = vec4(col, clamp(alpha, 0.0, 0.92));
}
