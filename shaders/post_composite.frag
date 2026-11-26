#version 330 core
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform int uEnableBloom;
uniform float uBloomStrength;
out vec4 FragColor;

void main() {
    vec3 hdr = texture(uSceneTex, vUV).rgb;
    if (uEnableBloom != 0) {
        vec3 bloom = texture(uBloomTex, vUV).rgb;
        hdr += bloom * uBloomStrength;
    }
    // Subtle ACES-inspired soft shoulder compression so bright cores stay crisp
    vec3 mapped = hdr / (hdr + vec3(0.85));
    mapped = pow(mapped, vec3(1.0 / 1.08));
    FragColor = vec4(mapped, 1.0);
}
