#version 330 core
// One ordered triangle instance references persistent atlas geometry.
layout(location = 0) in vec4 a_Axes;
layout(location = 1) in vec2 a_Origin;
layout(location = 2) in vec4 a_Tint;
layout(location = 3) in int a_FirstVertex;
layout(location = 4) in float a_ReceiveEnvironment;
uniform samplerBuffer u_Geometry;
uniform vec2 u_Viewport;
out vec4 v_Color;
out vec2 v_Pixel;
flat out float v_ReceiveEnvironment;

void main()
{
    int texel = (a_FirstVertex + gl_VertexID) * 2;
    vec4 position = texelFetch(u_Geometry, texel);
    vec4 color = texelFetch(u_Geometry, texel + 1);
    vec2 pixel = a_Origin + a_Axes.xy * position.x + a_Axes.zw * position.y;
    vec2 ndc = pixel / u_Viewport * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
    v_Color = color * a_Tint;
    v_Pixel = pixel;
    v_ReceiveEnvironment = a_ReceiveEnvironment;
}
