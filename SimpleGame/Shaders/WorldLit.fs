#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec4 v_Color;
in vec4 v_Shadow;
in float v_Emission;
in vec2 v_UV;
flat in vec4 v_Ring;
in vec3 v_RingPoint;
uniform sampler2D u_BaseColor;
uniform bool u_Textured;
uniform float u_AlphaCutoff;
uniform vec2 u_Surface; // roughness, metallic
uniform sampler2D u_Detail;
uniform bool u_HasDetail;
uniform sampler2D u_Environment;
uniform bool u_HasEnvironment;
uniform sampler2D u_Shadow;
uniform bool u_ShadowsEnabled;
uniform bool u_HDR;
uniform bool u_Dream;
uniform float u_Clock;
uniform vec2 u_PostalLamps[3];
out vec4 FragColor;
void main()
{
    vec3 mist=u_Dream ? vec3(.087,.054,.092) : vec3(.028,.050,.049);
    float distanceToCenter=length(v_Position.xz);
    float fog=smoothstep(680.,1220.,distanceToCenter);
    float lowMist=(1.-smoothstep(8.,95.,v_Position.y))*smoothstep(280.,900.,distanceToCenter);
    fog+=lowMist*.18*(1.-fog);
    if(v_Ring.w<0.)
    {
        if(v_RingPoint.z<.99) discard;
        float d=length(v_RingPoint.xy), aa=max(fwidth(d),.001);
        float edge=1.-smoothstep(v_Ring.y*.35,v_Ring.y+aa,abs(d-v_Ring.x));
        float alpha=edge, pulse=0.;
        if(v_Ring.z>=0.)
        {
            pulse=1.-smoothstep(0.,v_Ring.y*2.+aa,abs(d-v_Ring.z*v_Ring.x));
            alpha=max(edge,max(pulse*.78,.11*(1.-smoothstep(v_Ring.x-aa,v_Ring.x+aa,d))));
        }
        if(alpha<.008) discard;
        vec3 rgb=mix(v_Color.rgb,vec3(1.,.74,.34),pulse*.7);
        FragColor=vec4(u_HDR ? pow(rgb,vec3(2.2))*1.35 : rgb,alpha*v_Color.a);
        return;
    }
    vec4 albedo=u_Textured ? texture(u_BaseColor,v_UV):vec4(1);
    vec3 n=normalize(v_Normal), light=normalize(vec3(-1000,1900,800));
    float roughness=u_Surface.x;
    if(u_HasDetail)
    {
        vec4 detail=texture(u_Detail,v_UV);
        albedo.rgb*=2.0*detail.b;
        roughness=mix(roughness,detail.a,.5);
        vec3 px=dFdx(v_Position), py=dFdy(v_Position);
        vec2 ux=dFdx(v_UV), uy=dFdy(v_UV);
        float determinant=ux.x*uy.y-ux.y*uy.x;
        vec3 tangent=(px*uy.y-py*ux.y)*sign(determinant);
        tangent-=n*dot(n,tangent);
        if(abs(determinant)>1e-12 && dot(tangent,tangent)>1e-12)
        {
            tangent=normalize(tangent);
            vec3 bitangent=cross(n,tangent)*sign(dot(cross(n,tangent),(py*ux.x-px*uy.x)*sign(determinant)));
            vec2 xy=(detail.rg*2.0-1.0)*.75;
            n=normalize(tangent*xy.x+bitangent*xy.y+n*sqrt(max(.001,1.0-dot(xy,xy))));
        }
    }
    if(albedo.a*v_Color.a<u_AlphaCutoff) discard;
    // The sender and geometry share camera-relative coordinates. Their difference
    // anchors the rain sheen to the paving when the courier or camera moves.
    float wet=0.;
    if(!u_Dream && n.y>.75 && abs(v_Position.y)<6. && u_HasEnvironment)
    {
        vec2 street=v_Position.xz-u_PostalLamps[0];
        float patch=sin(street.x*.031+street.y*.009)*sin(street.y*.046);
        wet=smoothstep(-.30,.72,patch)*smoothstep(.75,.97,n.y);
        roughness=mix(roughness,min(roughness,.20),wet*.82);
        n=normalize(n+vec3(.028*wet*sin(street.y*.34-u_Clock*2.2),0.,0.));
    }
    vec3 shadow=v_Shadow.xyz/v_Shadow.w*.5+.5;
    float blocked=0;
    if(u_ShadowsEnabled && all(greaterThanEqual(shadow,vec3(0))) && all(lessThanEqual(shadow,vec3(1))))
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
    vec3 h=normalize(light+eye);
    float diffuse=max(dot(n,light),0), facing=max(dot(n,eye),.001);
    float alpha=pow(clamp(roughness,.16,1.0),2.0), a2=alpha*alpha;
    float nh=max(dot(n,h),0), denom=nh*nh*(a2-1.0)+1.0;
    float distribution=a2/max(.00001,3.14159*denom*denom);
    float visibility=.5/max(.001,diffuse*sqrt(facing*facing*(1.0-a2)+a2)
                                 +facing*sqrt(diffuse*diffuse*(1.0-a2)+a2));
    vec3 f0=mix(vec3(.04),base,u_Surface.y);
    vec3 fresnel=f0+(1.0-f0)*pow(1.0-clamp(dot(h,eye),0.0,1.0),5.0);
    vec3 ambient=u_Dream ? vec3(.37,.22,.39):vec3(.115,.185,.195);
    vec3 key=u_Dream ? vec3(1.06,.69,.55):vec3(.89,.66,.46);
    base*=1.-.18*wet;
    vec3 color=base*ambient*mix(.65,1.15,n.y*.5+.5);
    if(u_HasEnvironment)
    {
        vec3 r=reflect(-eye,n);
        float u=atan(r.z,r.x)*.15915494+.5;
        float v=clamp(acos(clamp(r.y,-1.,1.))*.31830989,.5/96.,1.-.5/96.);
        float band=clamp((roughness-.04)/.96,0.,1.)*5.;
        vec3 low=textureLod(u_Environment,vec2(u,(floor(band)+v)/6.),0.).rgb;
        vec3 high=textureLod(u_Environment,vec2(u,(min(5.,floor(band)+1.)+v)/6.),0.).rgb;
        vec3 reflectance=f0+(max(vec3(1.-roughness),f0)-f0)*pow(1.-min(facing,1.),5.);
        color+=12.*mix(low,high,fract(band))*reflectance*(1.-.35*blocked);
    }
    color+=key*diffuse*(1-blocked*.85)*((1.0-u_Surface.y)*(1.0-fresnel)*base+
                                       distribution*visibility*fresnel);
    if(!u_Dream)
    {
        // Overcast sky at night: keep a cool silhouette on walls while leaving
        // the street dark enough for the scattered postal lights to own the scene.
        color*=mix(vec3(.33,.51,.59),vec3(.19,.28,.32),smoothstep(.55,.98,n.y));
        float rim=1.-min(facing,1.);
        color+=vec3(.024,.053,.064)*rim*rim*(1.-smoothstep(.42,.96,n.y));
    }
    color+=base*max(v_Emission,0)*(u_Dream ? 1. : 1.55);
    if(!u_Dream && length(v_Position.xz-u_PostalLamps[0])<860.)
    {
        const vec3 lanterns[3]=vec3[](vec3(1.16,.34,.095),vec3(.12,.64,.59),vec3(.78,.25,.40));
        vec3 reflected=reflect(-eye,n);
        for(int i=0;i<3;++i)
        {
            vec3 ray=vec3(u_PostalLamps[i].x,66.,u_PostalLamps[i].y)-v_Position;
            float d2=dot(ray,ray);
            if(d2>=155.*155.) continue;
            if(u_ShadowsEnabled)
            {
                // Integrate a compact fog glow only along the visible camera segment.
                float closest=clamp(dot(ray,eye),0.,length(vec3(220,720,900)-v_Position));
                vec3 offset=ray-eye*closest;
                float glow=max(0.,1.-dot(offset,offset)/(42.*42.));
                color+=lanterns[i]*glow*glow*.085*smoothstep(0.,24.,closest)
                    *(1.-smoothstep(115.*115.,155.*155.,d2));
            }
            float pool=max(0.,1.-d2/(155.*155.));
            float incidence=max(0.,dot(n,ray)*inversesqrt(max(d2,1.)));
            vec3 response=base+.045;
            if(u_ShadowsEnabled && roughness<.65 && incidence>0.)
            {
                // Closest approach of the reflected view ray to this finite lamp.
                float along=dot(reflected,ray);
                float radius=6.+roughness*max(along,0.)*.35;
                float miss2=max(0.,d2-along*along);
                float coverage=along>0. ? 1.-smoothstep(0.,radius*radius,miss2) : 0.;
                response+=f0*coverage*8.*(1.-smoothstep(.2,.65,roughness));
            }
            color+=response*lanterns[i]*pool*pool*incidence*1.8;
        }
    }
    color=mix(color,mist,fog);
    if(u_Dream && v_Color.a<.9)
        color+=vec3(.035,.06,.10)*(0.5+0.5*sin(v_Position.y*.11-u_Clock*.7));
    if(!u_HDR) color=pow(color/(color+vec3(1)),vec3(1.0/2.2));
    FragColor=vec4(color,v_Color.a*albedo.a);
}
