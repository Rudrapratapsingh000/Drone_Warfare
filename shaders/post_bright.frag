#version 330 core
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform float uThreshold;
out vec4 FragColor;
void main() {
    vec3 col = texture(uSceneTex, vUV).rgb;
    float brightness = dot(col, vec3(0.2126, 0.7152, 0.0722));
    if (brightness > uThreshold) {
        FragColor = vec4(col * (brightness - uThreshold), 1.0);
    } else {
        FragColor = vec4(0.0, 0.0, 0.0, 1.0);
    }
}
