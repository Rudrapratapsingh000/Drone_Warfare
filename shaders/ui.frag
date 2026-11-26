#version 330 core
in vec2 vUV;
in vec4 vColor;

uniform sampler2D uFontTex;
uniform int uUseTexture;

out vec4 FragColor;

void main() {
    if (uUseTexture != 0) {
        float alpha = texture(uFontTex, vUV).r;
        FragColor = vec4(vColor.rgb, vColor.a * alpha);
    } else {
        FragColor = vColor;
    }
}
