#version 410 core
#pragma inject_attributes
in vec2 v_UV;
in float v_Alpha;
out vec4 o_Color;

void main() {
    float alpha = (1.0 - smoothstep(0.12, 1.0, dot(v_UV, v_UV))) * v_Alpha * 0.47;
    if (alpha < 0.015) discard;
    o_Color = vec4(0.84, 0.91, 1.0, alpha);
}
