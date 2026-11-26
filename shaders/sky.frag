#version 330 core
in vec3 vDir;
uniform float uTime;
out vec4 FragColor;

void main() {
    vec3 d = normalize(vDir);
    float h = clamp(d.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 zenith = vec3(0.025, 0.045, 0.095);
    vec3 horizon = vec3(0.065, 0.125, 0.220);
    vec3 nadir = vec3(0.020, 0.032, 0.062);

    vec3 col = (d.y >= 0.0)
        ? mix(horizon, zenith, pow(clamp(d.y, 0.0, 1.0), 0.65))
        : mix(horizon, nadir, pow(clamp(-d.y, 0.0, 1.0), 0.6));

    // Distant futuristic industrial horizon glow & sky grid bands
    float horizonBand = exp(-abs(d.y) * 14.0);
    col += vec3(0.0, 0.55, 0.78) * horizonBand * 0.22;

    float azim = atan(d.z, d.x);
    float ring = smoothstep(0.992, 0.999, sin(d.y * 38.0)) * smoothstep(0.08, 0.35, d.y);
    float merid = smoothstep(0.994, 0.999, sin(azim * 16.0)) * smoothstep(0.10, 0.45, d.y);
    col += vec3(0.0, 0.45, 0.65) * max(ring, merid) * 0.14;

    // Subtle atmospheric stars / high energy motes
    vec3 cell = floor(d * 95.0);
    float hash = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
    if (hash > 0.995 && d.y > 0.08) {
        float pulse = 0.65 + 0.35 * sin(uTime * 2.0 + hash * 40.0);
        col += vec3(0.5, 0.85, 1.0) * pulse * 0.45;
    }

    FragColor = vec4(col, 1.0);
}
