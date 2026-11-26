#version 330 core
in vec2 vUV;

uniform sampler2D uSSAOInput;
uniform sampler2D uNormalDepthTex;
uniform vec2 uTexelSize;

out vec4 FragColor;

void main() {
    float centerDepth = texture(uNormalDepthTex, vUV).w;
    if (centerDepth <= 0.01) {
        FragColor = vec4(1.0);
        return;
    }

    float result = 0.0;
    float weightSum = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 off = vec2(float(x), float(y)) * uTexelSize;
            float sDepth = texture(uNormalDepthTex, vUV + off).w;
            float depthDiff = abs(centerDepth - sDepth);
            float w = exp(-depthDiff * 1.5);
            result += texture(uSSAOInput, vUV + off).r * w;
            weightSum += w;
        }
    }
    float ao = result / max(weightSum, 0.0001);
    FragColor = vec4(ao, ao, ao, 1.0);
}
