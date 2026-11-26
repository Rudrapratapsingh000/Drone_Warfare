#version 330 core
layout(location = 0) in vec2 aCorner; // (-0.5..0.5)
layout(location = 1) in vec3 aInstPos;
layout(location = 2) in float aInstSize;
layout(location = 3) in vec4 aInstColor;

uniform mat4 uView;
uniform mat4 uProj;
uniform vec3 uCamRight;
uniform vec3 uCamUp;

out vec2 vLocal;
out vec4 vColor;

void main() {
    vec3 worldPos = aInstPos + (uCamRight * aCorner.x + uCamUp * aCorner.y) * aInstSize;
    vLocal = aCorner * 2.0; // -1..1
    vColor = aInstColor;
    gl_Position = uProj * uView * vec4(worldPos, 1.0);
}
