#version 330 core
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_CornerA;
layout(location = 2) in vec2 a_CornerB;
layout(location = 3) in vec2 a_CornerC;
layout(location = 4) in vec2 a_CornerD;
layout(location = 5) in vec4 a_Color;
layout(location = 6) in float a_Emission;
layout(location = 7) in float a_Flip;
layout(location = 8) in float a_Shape;
flat out float v_Shape;
out vec2 v_UV;
out vec4 v_Color;
out float v_Emission;

void main()
{
    // A cached unit mesh serves rectangles, arbitrary quads, lines, ellipses and images.
    vec2 top = mix(a_CornerA, a_CornerB, a_Position.x);
    vec2 bottom = mix(a_CornerD, a_CornerC, a_Position.x);
    vec2 position = mix(top, bottom, a_Position.y);
    gl_Position = vec4(position.x / 640.0 - 1.0, 1.0 - position.y / 360.0, 0.0, 1.0);
    v_UV = vec2(mix(a_Position.x, 1.0 - a_Position.x, a_Flip), a_Position.y);
    v_Color = a_Color;
    v_Emission = a_Emission;
    v_Shape = a_Shape;
}
