#version 440

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;

layout(std140, binding = 0) uniform Uniforms {
    mat4 mvp;
    vec4 params; // x: alpha
} u;

layout(location = 0) out vec4 vColor;

void main()
{
    vColor = vec4(color, u.params.x);
    gl_Position = u.mvp * vec4(position, 1.0);
}
