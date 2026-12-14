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

out vec4 FragColor;

void main() {
    vec3 n = normalize(vWorldNormal);
    vec3 sunDir = normalize(uSunDir);

    float ndotl = max(dot(n, sunDir), 0.0);
    float hemi = 0.5 + 0.5 * n.y;
    vec3 ambient = mix(vec3(0.20, 0.24, 0.30), vec3(0.46, 0.54, 0.66), hemi);
    vec3 sunLight = vec3(1.06, 0.98, 0.86) * ndotl;

    // Subtle slope rock shading + snow cap blend at high elevation
    float slope = 1.0 - clamp(n.y, 0.0, 1.0);
    vec3 rockColor = vec3(0.42, 0.40, 0.38);
    vec3 baseColor = mix(vColor, rockColor, smoothstep(0.28, 0.65, slope));
    float snowMask = smoothstep(52.0, 68.0, vWorldPos.y) * (1.0 - smoothstep(0.45, 0.75, slope));
    baseColor = mix(baseColor, vec3(0.92, 0.95, 0.98), snowMask);

    baseColor = mix(baseColor, uLodTint, uLodTintStrength);
    vec3 lit = baseColor * (ambient * 0.68 + sunLight * 0.85);

    float dist = length(vWorldPos - uCameraPos);
    float fogFactor = clamp((dist - uFogStart) / max(uFogEnd - uFogStart, 1.0), 0.0, 1.0);
    fogFactor = fogFactor * fogFactor;
    lit = mix(lit, uFogColor, fogFactor);

    FragColor = vec4(lit, 1.0);
}
