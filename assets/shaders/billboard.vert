#version 450 core

layout(location = 0) in vec2 aLocalPos;
layout(location = 1) in vec2 aTexCoord;

uniform mat4 uViewProj;
uniform vec3 uWorldBase;
uniform vec3 uCameraRight;
uniform vec2 uSize;

out vec2 vTexCoord;
out vec3 vWorldPos;

void main() {
    vec3 worldPos =
        uWorldBase + uCameraRight * (aLocalPos.x * uSize.x) + vec3(0.0, aLocalPos.y * uSize.y, 0.0);
    vTexCoord = aTexCoord;
    vWorldPos = worldPos;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
