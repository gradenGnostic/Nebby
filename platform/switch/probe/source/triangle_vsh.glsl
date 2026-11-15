#version 450
layout(location = 0) out vec3 vertex_color;

void main()
{
    const vec2 positions[3] = vec2[3](
        vec2(-0.72, -0.68), vec2(0.72, -0.68), vec2(0.0, 0.72));
    const vec3 colors[3] = vec3[3](
        vec3(1.0, 0.12, 0.08), vec3(0.08, 1.0, 0.22), vec3(0.12, 0.3, 1.0));
    gl_Position = vec4(positions[gl_VertexID], 0.0, 1.0);
    vertex_color = colors[gl_VertexID];
}
