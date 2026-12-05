#version 410 core
#pragma inject_attributes

in vec3 a_Position;
out vec3 v_Direction;

layout(std140) uniform ub_Camera {
    mat4 u_Projection;
    mat4 u_View;
};

void main() {
    v_Direction = a_Position;
    vec4 clip = u_Projection * vec4(mat3(u_View) * a_Position, 1.0);
    gl_Position = clip.xyww;
}
