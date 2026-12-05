#version 440

// Writes the distance from the eye to the surface (view space is centered on the eye).
layout(location = 0) in vec3 vViewPos;
layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = vec4(length(vViewPos), 0.0, 0.0, 1.0);
}
