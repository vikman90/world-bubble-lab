#version 450 core

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;

uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec3 vColor;

void main() {
    vWorldPos = aPosition;
    vWorldNormal = normalize(aNormal);
    vColor = aColor;
    gl_Position = uViewProj * vec4(aPosition, 1.0);
}
