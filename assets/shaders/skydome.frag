#version 450 core

in vec3 vRayDir;

uniform vec3 uSunDir;
uniform vec3 uHorizonColor;

out vec4 FragColor;

float hash1D(float n) { return fract(sin(n) * 43758.5453123); }

float valueNoise1D(float x) {
    float i = floor(x);
    float f = fract(x);
    float u = f * f * (3.0 - 2.0 * f);
    return mix(hash1D(i), hash1D(i + 1.0), u);
}

float mountainFbm(float angle, float freq, float seedOffset) {
    float sum = 0.0;
    float amp = 0.5;
    float f = freq;
    for (int i = 0; i < 4; ++i) {
        float ridge = 1.0 - abs(valueNoise1D(angle * f + seedOffset) * 2.0 - 1.0);
        sum += amp * ridge;
        f *= 2.07;
        amp *= 0.5;
    }
    return sum;
}

void main() {
    vec3 dir = normalize(vRayDir);
    vec3 sunDir = normalize(uSunDir);

    float elev = clamp(dir.y, -0.35, 1.0);
    vec3 zenithColor = vec3(0.16, 0.39, 0.72);
    vec3 midSkyColor = vec3(0.45, 0.67, 0.89);

    vec3 sky = mix(uHorizonColor, midSkyColor, smoothstep(0.0, 0.25, max(elev, 0.0)));
    sky = mix(sky, zenithColor, smoothstep(0.20, 0.85, max(elev, 0.0)));

    // Sun halo and disc
    float sunCos = max(dot(dir, sunDir), 0.0);
    sky += vec3(1.0, 0.85, 0.62) * pow(sunCos, 16.0) * 0.35;
    sky += vec3(1.0, 0.96, 0.86) * smoothstep(0.9988, 0.9997, sunCos) * 1.4;

    // 3-layer procedural mountain range silhouette along the horizon
    float azimuth = atan(dir.z, dir.x);
    float ridgeFar = 0.032 + 0.085 * mountainFbm(azimuth, 3.5, 11.3);
    float ridgeMid = 0.015 + 0.055 * mountainFbm(azimuth, 5.2, 47.9);
    float ridgeNear = -0.005 + 0.036 * mountainFbm(azimuth, 7.8, 93.1);

    vec3 farMtnColor = mix(uHorizonColor, vec3(0.36, 0.45, 0.58), 0.55);
    vec3 midMtnColor = mix(uHorizonColor, vec3(0.24, 0.32, 0.44), 0.72);
    vec3 nearMtnColor = mix(uHorizonColor, vec3(0.16, 0.22, 0.30), 0.85);

    if (dir.y < ridgeFar) {
        float edge = smoothstep(ridgeFar, ridgeFar - 0.004, dir.y);
        sky = mix(sky, farMtnColor, edge);
    }
    if (dir.y < ridgeMid) {
        float edge = smoothstep(ridgeMid, ridgeMid - 0.004, dir.y);
        sky = mix(sky, midMtnColor, edge);
    }
    if (dir.y < ridgeNear) {
        float edge = smoothstep(ridgeNear, ridgeNear - 0.004, dir.y);
        sky = mix(sky, nearMtnColor, edge);
    }

    // Subtle ground haze below horizon
    if (dir.y < -0.01) {
        sky = mix(sky, uHorizonColor * 0.75, smoothstep(-0.01, -0.25, dir.y));
    }

    FragColor = vec4(sky, 1.0);
}
