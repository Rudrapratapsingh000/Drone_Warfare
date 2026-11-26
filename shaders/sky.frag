#version 330 core
in vec3 vDir;
uniform float uTime;
uniform samplerCube uEnvMap;
out vec4 FragColor;

void main() {
    vec3 d = normalize(vDir);
    vec3 col = textureLod(uEnvMap, d, 0.0).rgb * 1.1;

    // Distant twilight sky zenith/horizon accent matching Neon Foundry skylight bays
    float horizonBand = exp(-abs(d.y) * 16.0);
    col += vec3(0.0, 0.12, 0.24) * horizonBand;

    float azim = atan(d.z, d.x);
    float ring = smoothstep(0.992, 0.999, sin(d.y * 36.0)) * smoothstep(0.08, 0.35, d.y);
    float merid = smoothstep(0.994, 0.999, sin(azim * 16.0)) * smoothstep(0.10, 0.45, d.y);
    col += vec3(0.0, 0.14, 0.26) * max(ring, merid);

    vec3 cell = floor(d * 95.0);
    float hash = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    if (hash > 0.996 && d.y > 0.10) {
        float pulse = 0.65 + 0.35 * sin(uTime * 2.0 + hash * 40.0);
        col += vec3(0.15, 0.32, 0.55) * pulse;
    }

    FragColor = vec4(col, 1.0);
}
