#version 330 core
layout(location=0) in vec3 a_Position;
layout(location=2) in mat4 a_Model;
layout(location=6) in vec4 a_Color;
layout(location=8) in vec2 a_UV;
layout(location=9) in vec4 a_Joints;
layout(location=10) in vec4 a_Weights;
layout(location=11) in vec4 a_Animation;
uniform sampler2D u_Poses;
uniform bool u_Skinned;
uniform bool u_FlipUV;
mat4 pose(int joint,int frame)
{
    int x=joint*4;
    return mat4(texelFetch(u_Poses,ivec2(x,frame),0),texelFetch(u_Poses,ivec2(x+1,frame),0),
        texelFetch(u_Poses,ivec2(x+2,frame),0),texelFetch(u_Poses,ivec2(x+3,frame),0));
}
mat4 skin()
{
    if(!u_Skinned) return mat4(1);
    mat4 result=mat4(0);
    for(int i=0;i<4;i++)
    {
        if(a_Weights[i]>0)
        {
            mat4 first=pose(int(a_Joints[i]),int(a_Animation.x));
            mat4 next=pose(int(a_Joints[i]),int(a_Animation.y));
            result+=(first*(1-a_Animation.z)+next*a_Animation.z)*a_Weights[i];
        }
    }
    return result;
}
out vec2 v_UV;
out float v_Alpha;
uniform mat4 u_Light;
void main()
{
    v_UV=vec2(a_UV.x,u_FlipUV ? 1-a_UV.y:a_UV.y);
    v_Alpha=a_Color.a;
    gl_Position=u_Light*a_Model*skin()*vec4(a_Position,1);
}
