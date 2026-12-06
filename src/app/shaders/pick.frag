#version 440

// Pick pass: R = distance from the eye to the surface (view space is centered on the eye),
// G = object id (0 = nothing hit, from the cleared target).
layout(location = 0) in vec3 vViewPos;

layout(std140, binding = 0) uniform Uniforms {
    mat4 mvp;
    mat4 modelView;
    vec4 color;
    vec4 info;     // x: object id
    vec4 overhang; // unused here; keeps the block identical to mesh.vert (GL links them)
} u;

layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = vec4(length(vViewPos), u.info.x, 0.0, 1.0);
}
