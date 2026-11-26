#version 330 core
in vec2 vUV;
in vec3 vWorldPos;
in vec3 vNormal;

uniform vec3 uCameraPos;
uniform vec3 uColor;
uniform float uTime;
uniform float uOpacity;
uniform float uHitPulse;

out vec4 FragColor;

// True hexagonal lattice distance
float HexDist(vec2 p) {
    p = abs(p);
    float c = dot(p, normalize(vec2(1.0, 1.7320508)));
    return max(c, p.x);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);
    float fresnel = pow(1.0 - abs(dot(N, V)), 2.1);

    // Seamless spherical/hexagonal honeycomb tiling
    vec2 r = vec2(1.0, 1.7320508);
    vec2 h = r * 0.5;
    vec2 uv = vUV * vec2(22.0, 12.0) + vec2(uTime * 0.12, 0.0);
    vec2 a = mod(uv, r) - h;
    vec2 b = mod(uv - h, r) - h;
    vec2 gv = (dot(a, a) < dot(b, b)) ? a : b;
    float edgeDist = 0.5 - HexDist(gv);
    float hexLine = 1.0 - smoothstep(0.03, 0.09, edgeDist);

    float wave = 0.72 + 0.28 * sin(vUV.y * 28.0 - uTime * 5.2);
    float alpha = (0.10 + fresnel * 0.72 + hexLine * (0.28 + 0.25 * fresnel) + uHitPulse * 0.42) * uOpacity;
    vec3 col = pow(uColor, vec3(2.2)) * (1.2 + fresnel * 1.6 + hexLine * 1.1 + uHitPulse * 2.0) * wave;

    FragColor = vec4(col, clamp(alpha, 0.0, 0.94));
}
