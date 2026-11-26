#version 330 core
in vec2 vLocal;
in vec4 vColor;
out vec4 FragColor;

void main() {
    float r = length(vLocal);
    if (r > 1.0) discard;
    float falloff = pow(1.0 - r, 1.85);
    FragColor = vec4(vColor.rgb, vColor.a * falloff);
}
