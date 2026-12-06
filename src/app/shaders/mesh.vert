#version 440

layout(location = 0) in vec3 position;

layout(std140, binding = 0) uniform Uniforms {
    mat4 mvp;
    mat4 modelView;
    vec4 color;
    vec4 info;     // x: object id (for the pick pass), y: 1 = tint overhangs of this item
    vec4 overhang; // xyz: world up in view space, w: cos(threshold)
} u;

layout(location = 0) out vec3 vViewPos;

void main()
{
    vViewPos = (u.modelView * vec4(position, 1.0)).xyz;
    gl_Position = u.mvp * vec4(position, 1.0);
}
