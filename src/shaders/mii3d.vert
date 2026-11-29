#version 450

// A vertex of the toolbar Mii: a body or book vertex in its bone's space, or a corner of the face
// picture already in model space, taken to model space by its palette matrix and onto the
// offscreen picture by an orthographic view. The outline pass pushes each vertex out along its
// normal and paints it the outline's color.

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
// Palette entry, paint, and the face picture's u and v.
layout(location = 2) in vec4 in_extra;

// x and y as scale and offset pairs, then z's, then the outline's width in model units and 1 for
// the outline pass.
layout(location = 0) uniform vec4 view[2];
// Favorite, pants, pages, spine and face, as MiiFigurePaint counts them.
layout(location = 2) uniform vec4 paints[5];
// Three rows a matrix.
layout(location = 7) uniform vec4 palette[192];

layout(location = 0) out vec3 normal;
layout(location = 1) out vec4 color;
// u, v, 1 for the face picture, 1 for lighting.
layout(location = 2) out vec4 extra;

void main()
{
    int entry = int(in_extra.x + 0.5) * 3;
    vec4 x = palette[entry];
    vec4 y = palette[entry + 1];
    vec4 z = palette[entry + 2];
    vec3 local = in_position + in_normal * view[1].z;
    vec4 p = vec4(local, 1.0);
    vec3 model = vec3(dot(x, p), dot(y, p), dot(z, p));
    normal = vec3(dot(x.xyz, in_normal), dot(y.xyz, in_normal), dot(z.xyz, in_normal));
    int paint = int(in_extra.y + 0.5);
    bool outline = view[1].w > 0.5;
    bool face = paint == 4;
    color = outline ? vec4(0.12, 0.1, 0.1, 1.0) : paints[paint];
    extra = vec4(in_extra.zw, face && !outline ? 1.0 : 0.0, outline || face ? 0.0 : 1.0);
    gl_Position = vec4(model.x * view[0].x + view[0].y, model.y * view[0].z + view[0].w, model.z * view[1].x + view[1].y, 1.0);
}
