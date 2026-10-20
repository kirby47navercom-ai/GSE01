#version 330 core
in vec2 v_UV;
in float v_Alpha;
uniform sampler2D u_BaseColor;
uniform bool u_Textured;
uniform float u_AlphaCutoff;
void main()
{
    if((u_Textured ? texture(u_BaseColor,v_UV).a:1.0)*v_Alpha<u_AlphaCutoff) discard;
}
