#version 430
layout(binding=0) uniform sampler2D depth_source;
layout(binding=1) uniform usampler2D stencil_source;
layout(location=0) out vec4 rgba;
void main() {
    ivec2 size = textureSize(depth_source, 0);
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    // Guest tiled row zero is the bottom row of the host render target.
    pixel.y = size.y - 1 - pixel.y;
    uint depth = min(uint(roundEven(clamp(texelFetch(depth_source, pixel, 0).r, 0.0, 1.0) * 16777215.0)), 16777215u);
    uint stencil = texelFetch(stencil_source, pixel, 0).r & 255u;
    // PICA D24S8 is little-endian [Z0 Z1 Z2 S], and PICA RGBA8
    // interprets those bytes as [A B G R]. Preserve all four channels.
    rgba = vec4(float(stencil), float((depth >> 16) & 255u),
                float((depth >> 8) & 255u), float(depth & 255u)) / 255.0;
}
