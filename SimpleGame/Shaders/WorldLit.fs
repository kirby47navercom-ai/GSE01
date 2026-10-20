#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec4 v_Color;
in vec4 v_Shadow;
in float v_Emission;
in vec2 v_UV;
uniform sampler2D u_BaseColor;
uniform bool u_Textured;
uniform float u_AlphaCutoff;
uniform sampler2D u_Shadow;
uniform bool u_HDR;
uniform bool u_Dream;
uniform float u_Clock;
out vec4 FragColor;
void main()
{
    vec4 albedo=u_Textured ? texture(u_BaseColor,v_UV):vec4(1);
    if(albedo.a*v_Color.a<u_AlphaCutoff) discard;
    vec3 n=normalize(v_Normal), light=normalize(vec3(-1000,1900,800));
    vec3 shadow=v_Shadow.xyz/v_Shadow.w*.5+.5;
    float blocked=0;
    if(all(greaterThanEqual(shadow,vec3(0))) && all(lessThanEqual(shadow,vec3(1))))
    {
        float bias=max(.0005,.0018*(1-dot(n,light)));
        vec2 pixel=1.0/vec2(textureSize(u_Shadow,0));
        for(int x=-1;x<=1;x++) for(int y=-1;y<=1;y++)
            blocked+=shadow.z-bias>texture(u_Shadow,shadow.xy+vec2(x,y)*pixel).r ? 1.0:0.0;
        blocked/=9.0;
    }
    // GL_SRGB8_ALPHA8 already decodes texture color; only instance tint needs decoding.
    vec3 base=pow(max(v_Color.rgb,vec3(0)),vec3(2.2))*albedo.rgb;
    vec3 eye=normalize(vec3(220,720,900)-v_Position);
    float diffuse=max(dot(n,light),0), spec=pow(max(dot(n,normalize(light+eye)),0),48);
    vec3 ambient=u_Dream ? vec3(.34,.27,.48):vec3(.20,.30,.42);
    vec3 key=u_Dream ? vec3(1.0,.83,.68):vec3(.76,.86,1.0);
    vec3 color=base*(ambient+key*diffuse*(1-blocked*.75));
    color+=vec3(.17,.15,.12)*spec*(1-blocked)+base*max(v_Emission,0);
    float fog=smoothstep(1400,3100,length(vec3(220,720,900)-v_Position));
    vec3 mist=u_Dream ? vec3(.10,.065,.17):vec3(.025,.065,.10);
    color=mix(color,mist,fog*.75);
    if(u_Dream && v_Color.a<.9)
        color+=vec3(.035,.06,.10)*(0.5+0.5*sin(v_Position.y*.11-u_Clock*.7));
    if(!u_HDR) color=pow(color/(color+vec3(1)),vec3(1.0/2.2));
    FragColor=vec4(color,v_Color.a*albedo.a);
}
