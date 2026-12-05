#version 410 core
#pragma inject_attributes

in vec3 a_Position;
in vec2 a_TexCoord;
out vec2 v_UV;
out float v_Alpha;
uniform float u_Time;
layout(std140) uniform ub_Camera { mat4 u_Projection; mat4 u_View; };

float hash(float n) { return fract(sin(n) * 43758.5453); }

void main() {
    float id = float(gl_InstanceID) + 1.0;
    vec3 seed = vec3(hash(id * 13.1), hash(id * 73.9), hash(id * 41.7));
    vec3 eye = -transpose(mat3(u_View)) * u_View[3].xyz;
    vec3 drift = vec3(0.45, -0.65 - seed.x, 0.15) * u_Time;
    drift.x += sin(u_Time * 0.6 + id) * 0.45;
    vec3 offset = mod(seed * 40.0 + drift - eye + 20.0, 40.0) - 20.0;
    vec4 center = u_View * vec4(eye + offset, 1.0);
    center.xy += a_Position.xy * (0.02 + 0.055 * seed.z);
    v_UV = a_TexCoord * 2.0 - 1.0;
    float dist = length(offset);
    v_Alpha = smoothstep(1.0, 3.5, dist) * (1.0 - smoothstep(13.0, 19.5, dist));
    gl_Position = u_Projection * center;
}
