#version 410 core
#pragma inject_attributes

in vec3 v_Direction;
out vec4 o_Color;
uniform vec3 u_SunDirection;
uniform float u_Time;

float hash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p) {
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(cell), hash(cell + vec2(1, 0)), f.x),
               mix(hash(cell + vec2(0, 1)), hash(cell + 1.0), f.x), f.y);
}

float cloudField(vec2 p) {
    float value = 0.0;
    float weight = 0.53;
    for (int i = 0; i < 5; ++i) {
        value += weight * noise(p);
        p = mat2(1.78, -0.94, 0.94, 1.78) * p + 7.13;
        weight *= 0.5;
    }
    return value;
}

void main() {
    vec3 ray = normalize(v_Direction);
    vec3 sun = normalize(u_SunDirection);
    float mu = clamp(dot(ray, sun), 0.0, 1.0);
    vec3 horizon = mix(vec3(0.39, 0.52, 0.68), vec3(1.15, 0.67, 0.34), pow(mu, 8.0));
    vec3 sky = mix(horizon, vec3(0.023, 0.10, 0.31), pow(max(ray.y, 0.0), 0.32));
    sky += vec3(1.25, 0.55, 0.21) * pow(mu, 120.0);
    sky += vec3(9.0, 6.0, 3.5) * smoothstep(0.99991, 0.99999, mu);

    vec2 wind = vec2(u_Time * 0.008, 0.0);
    vec2 plane = ray.xz / max(ray.y + 0.07, 0.05) * vec2(1.1, 2.1) + wind;
    float field = cloudField(plane);
    float cover = smoothstep(0.49, 0.72, field) * smoothstep(0.005, 0.10, ray.y);
    float rim = clamp((field - cloudField(plane + sun.xz * 0.16)) * 3.0 + 0.5, 0.0, 1.0);
    vec3 cloud = mix(vec3(0.46, 0.55, 0.68), vec3(1.13, 1.03, 0.89), rim);
    sky = mix(sky, cloud, cover * 0.82);

    // Distant ridgelines form a continuous horizon beyond the terrain patch.
    vec2 azimuth = normalize(ray.xz + vec2(1e-6));
    float farRidge = -0.065 + 0.12 * cloudField(azimuth * 13.0);
    float nearRidge = -0.15 + 0.15 * cloudField(azimuth * 9.0 + 19.7);
    vec3 mist = mix(vec3(0.46, 0.55, 0.66), vec3(0.86, 0.68, 0.52), pow(mu, 4.0));
    float facets = cloudField(azimuth * 41.0 + ray.y * vec2(14.0, 33.0));
    vec3 rock = mix(vec3(0.26, 0.35, 0.46), vec3(0.56, 0.63, 0.69), facets);
    vec3 farColor = mix(mist, rock, 0.27 * exp(-9.0 * max(farRidge - ray.y, 0.0)));
    vec3 nearColor = mix(mist, rock, 0.65 * exp(-5.0 * max(nearRidge - ray.y, 0.0)));
    sky = mix(sky, farColor,
              1.0 - smoothstep(farRidge - 0.001, farRidge + 0.001, ray.y));
    sky = mix(sky, nearColor,
              1.0 - smoothstep(nearRidge - 0.001, nearRidge + 0.001, ray.y));
    o_Color = vec4(sky, 1.0);
}
