#version 450 core

layout(location = 0) in vec3 aPosition;

uniform mat4 uViewProjNoTranslation;

out vec3 vRayDir;

void main() {
    vRayDir = aPosition;
    vec4 pos = uViewProjNoTranslation * vec4(aPosition, 1.0);
    gl_Position = pos.xyww;
}
