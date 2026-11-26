#version 330 core
in vec2 vUV;

uniform sampler2D uSceneTex;
uniform sampler2D uBloomTex;
uniform int uEnableBloom;
uniform int uEnableFXAA;
uniform float uBloomStrength;
uniform vec2 uTexelSize;

out vec4 FragColor;

vec3 ACESFilm(vec3 x) {
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 SamplePostLDR(vec2 uv) {
    vec3 hdr = texture(uSceneTex, uv).rgb;
    if (uEnableBloom != 0) {
        hdr += texture(uBloomTex, uv).rgb * uBloomStrength;
    }
    vec3 mapped = ACESFilm(hdr * 1.12);
    return pow(mapped, vec3(1.0 / 2.2));
}

float Luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec3 rgbM = SamplePostLDR(vUV);
    if (uEnableFXAA == 0 || uTexelSize.x <= 0.0) {
        FragColor = vec4(rgbM, 1.0);
        return;
    }

    vec3 rgbNW = SamplePostLDR(vUV + vec2(-1.0, -1.0) * uTexelSize);
    vec3 rgbNE = SamplePostLDR(vUV + vec2( 1.0, -1.0) * uTexelSize);
    vec3 rgbSW = SamplePostLDR(vUV + vec2(-1.0,  1.0) * uTexelSize);
    vec3 rgbSE = SamplePostLDR(vUV + vec2( 1.0,  1.0) * uTexelSize);

    float lumaM  = Luma(rgbM);
    float lumaNW = Luma(rgbNW);
    float lumaNE = Luma(rgbNE);
    float lumaSW = Luma(rgbSW);
    float lumaSE = Luma(rgbSE);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float contrast = lumaMax - lumaMin;

    if (contrast < max(0.0416, lumaMax * 0.125)) {
        FragColor = vec4(rgbM, 1.0);
        return;
    }

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));
    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125, 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-4.0), vec2(4.0)) * uTexelSize;

    vec3 rgbA = 0.5 * (SamplePostLDR(vUV + dir * (1.0 / 3.0 - 0.5)) +
                       SamplePostLDR(vUV + dir * (2.0 / 3.0 - 0.5)));
    vec3 rgbB = rgbA * 0.5 + 0.25 * (SamplePostLDR(vUV + dir * -0.5) +
                                     SamplePostLDR(vUV + dir *  0.5));
    float lumaB = Luma(rgbB);
    FragColor = vec4((lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB, 1.0);
}
