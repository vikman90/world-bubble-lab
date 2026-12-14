#version 450 core

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec3 vColor;

uniform vec3 uCameraPos;
uniform vec3 uSunDir;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uLodTint;
uniform float uLodTintStrength;
uniform float uEnableFog;

out vec4 FragColor;

void main() {
    vec3 n = normalize(vWorldNormal);
    vec3 sunDir = normalize(uSunDir);

    float ndotl = max(dot(n, sunDir), 0.0);
    float hemi = 0.5 + 0.5 * n.y;
    vec3 ambient = mix(vec3(0.22, 0.25, 0.30), vec3(0.45, 0.52, 0.62), hemi);
    vec3 sunLight = vec3(1.05, 0.98, 0.88) * ndotl;

    vec3 baseColor = mix(vColor, uLodTint, uLodTintStrength);
    vec3 lit = baseColor * (ambient * 0.65 + sunLight * 0.85);

    if (uEnableFog > 0.5) {
        float dist = length(vWorldPos - uCameraPos);
        float fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 1.0), 0.0, 1.0);
        fogFactor = fogFactor * fogFactor;
        lit = mix(lit, uFogColor, fogFactor);
    }

    FragColor = vec4(lit, 1.0);
}
