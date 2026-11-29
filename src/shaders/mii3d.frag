#version 450

// The toolbar Mii's look: two bands of light from up front and to the left, a little ambient, and a
// rim of light around the edges, over the paint. The face picture goes on as it is, kept only where
// it's solid.

layout(location = 0) in vec3 normal;
layout(location = 1) in vec4 color;
layout(location = 2) in vec4 extra;

layout(binding = 0) uniform sampler2D face;

layout(location = 0) out vec4 fragColor;

void main()
{
    if (extra.z > 0.5) {
        vec4 texel = texture(face, extra.xy);
        if (texel.a < 0.5)
            discard;
        fragColor = vec4(texel.rgb, 1.0);
        return;
    }
    vec3 n = normalize(normal + vec3(0.0, 0.0, 0.0001));
    float light = dot(n, vec3(-0.41, 0.62, 0.67));
    float band = light > 0.2 ? 1.0 : 0.72;
    float rim = pow(1.0 - clamp(n.z, 0.0, 1.0), 3.0) * 0.22;
    vec3 lit = color.rgb * band + vec3(rim);
    fragColor = vec4(mix(color.rgb, min(lit, vec3(1.0)), extra.w), 1.0);
}
