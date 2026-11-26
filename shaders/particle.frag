#version 330 core
in vec2 vLocal;
in vec4 vColor;
out vec4 FragColor;

void main() {
    float r = length(vLocal);
    if (r > 1.0) discard;
    float falloff = pow(1.0 - r, 2.0);
    float hotCore = smoothstep(0.55, 0.0, r);
    vec3 lin = pow(max(vColor.rgb, vec3(0.0)), vec3(2.2));
    // Hot HDR core so plasma, explosions and thrusters bloom cleanly
    vec3 col = mix(lin * 1.35, (lin + vec3(0.45)) * 2.2, hotCore * 0.65);
    FragColor = vec4(col, vColor.a * falloff);
}
