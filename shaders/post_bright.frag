#version 330 core
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform float uThreshold;
out vec4 FragColor;

void main() {
    vec3 col = texture(uSceneTex, vUV).rgb;
    float brightness = dot(col, vec3(0.2126, 0.7152, 0.0722));
    // Soft knee bloom extraction in linear HDR space
    float knee = 0.25;
    float soft = clamp(brightness - uThreshold + knee, 0.0, 2.0 * knee);
    soft = (soft * soft) / max(4.0 * knee, 1e-5);
    float contrib = max(soft, brightness - uThreshold);
    contrib /= max(brightness, 1e-4);
    FragColor = vec4(col * clamp(contrib, 0.0, 4.0), 1.0);
}
