#version 440

// Flat shading: the face normal comes from screen-space derivatives of the view-space position,
// so no normal attribute is needed. The normal is flipped to face the viewer, which makes the
// result independent of triangle winding and of the backend's Y convention.

layout(location = 0) in vec3 vViewPos;

layout(std140, binding = 0) uniform Uniforms {
    mat4 mvp;
    mat4 modelView;
    vec4 color;
    vec4 info;     // x: object id (for the pick pass), y: 1 = tint overhangs of this item
    vec4 overhang; // xyz: world up in view space, w: cos(threshold)
} u;

layout(location = 0) out vec4 fragColor;

void main()
{
    vec3 n = normalize(cross(dFdx(vViewPos), dFdy(vViewPos)));
    vec3 v = normalize(-vViewPos);
    if (dot(n, v) < 0.0)
        n = -n;

    // Key light slightly above-left of the camera, plus a weak fill from the opposite side.
    vec3 key = normalize(vec3(-0.35, 0.55, 1.0));
    vec3 fill = normalize(vec3(0.6, -0.3, 0.7));
    float diffuse = max(dot(n, key), 0.0) * 0.75 + max(dot(n, fill), 0.0) * 0.2;
    float spec = pow(max(dot(n, normalize(key + v)), 0.0), 64.0) * 0.12;
    vec3 base = u.color.rgb;
    // Overhangs (Supports mode): the face slope from the horizontal is the angle between its normal and straight
    // down; flatter than the threshold -> tinted. The normal faces the viewer, which is the outer side for opaque
    // models seen from below.
    if (u.info.y > 0.5 && dot(n, -u.overhang.xyz) > u.overhang.w)
        base = mix(base, vec3(0.95, 0.25, 0.2), 0.65);
    vec3 c = base * (0.18 + diffuse) + vec3(spec);
    fragColor = vec4(c, u.color.a); // alpha < 1: semi-transparent (blended pipeline)
}
