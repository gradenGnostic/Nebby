#version 430
layout(binding=0) uniform sampler2D preview;
layout(binding=0,std140) uniform PreviewParams {
    vec4 rectangle;
    vec4 options;
} params;
layout(location=0) out vec4 color;
void main() {
    vec2 uv=(gl_FragCoord.xy-params.rectangle.xy)/params.rectangle.zw;
    // Snapshot images have guest texture-memory row orientation. Show the
    // complete attachment rotated into landscape, without exposure changes.
    vec4 value=texture(preview,vec2(uv.y,1.0-uv.x));
    color=vec4(params.options.x>0.5?value.rrr:value.rgb,1.0);
    // Colored border identifies stage without requiring a font/UI backend.
    if(any(lessThan(uv,vec2(0.015))) || any(greaterThan(uv,vec2(0.985))))
        color=vec4(params.options.yzw,1.0);
}
