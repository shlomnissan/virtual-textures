#version 410 core
#pragma inject_attributes

in vec2 v_TexCoord;
out vec4 o_Color;
uniform sampler2D u_Atlas;
uniform bool u_RoughnessOnly;

void main() {
    vec3 sampleColor = texture(u_Atlas, v_TexCoord).rgb;
    o_Color = vec4(u_RoughnessOnly ? vec3(sampleColor.g) : sampleColor, 1.0);
}
