#version 450 core

in vec2 vTexCoord;
in vec3 vWorldPos;

uniform sampler2D uBillboardTex;
uniform vec3 uCameraPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uLodTint;
uniform float uLodTintStrength;

out vec4 FragColor;

void main() {
    vec4 texel = texture(uBillboardTex, vTexCoord);
    if (texel.a < 0.25) {
        discard;
    }

    vec3 color = mix(texel.rgb, uLodTint, uLodTintStrength);
    float dist = length(vWorldPos - uCameraPos);
    float fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 1.0), 0.0, 1.0);
    fogFactor = fogFactor * fogFactor;
    color = mix(color, uFogColor, fogFactor);

    FragColor = vec4(color, 1.0);
}
