#version 330 core
in vec3 vViewNormal;
in float vViewZ;

out vec4 FragNormalDepth;

void main() {
    vec3 N = normalize(vViewNormal);
    if (!gl_FrontFacing) N = -N;
    FragNormalDepth = vec4(N * 0.5 + 0.5, vViewZ);
}
