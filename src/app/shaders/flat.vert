#version 440

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;

layout(std140, binding = 0) uniform Uniforms {
    mat4 mvp;
} u;

layout(location = 0) out vec3 vColor;

void main()
{
    vColor = color;
    gl_Position = u.mvp * vec4(position, 1.0);
}
