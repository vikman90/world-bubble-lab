#version 450 core

layout(location = 0) in vec3 aPosition;

uniform mat4 uViewProj;
uniform vec3 uBoxMin;
uniform vec3 uBoxMax;

void main() {
    vec3 worldPos = mix(uBoxMin, uBoxMax, aPosition);
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
