#version 330 core
in vec2 v_UV;
in vec4 v_Color;
in float v_Emission;
flat in float v_Shape;
uniform sampler2D u_Texture;
uniform int u_Textured; // 0: geometry, 1: font mask, 2: sRGB image, 3: printed illustration
uniform bool u_ScenePass;
uniform float u_Emission;
out vec4 FragColor;

void main()
{
    if (v_Shape > 0.5)
    {
        // Same inscribed 24-sided disk as the old triangle fan, on one cached quad.
        // Fold to one octant; test its three edge normals without per-fragment trigonometry.
        vec2 p = abs(v_UV * 2.0 - 1.0);
        p = vec2(max(p.x, p.y), min(p.x, p.y));
        float edge = max(dot(p, vec2(0.99144486, 0.13052619)),
            max(dot(p, vec2(0.92387953, 0.38268343)), dot(p, vec2(0.79335334, 0.60876143))));
        if (edge > 0.99144486)
        {
            discard;
        }
    }
    vec3 color = v_Color.rgb;
    float alpha = v_Color.a;
    if (u_ScenePass)
    {
        color = mix(color / 12.92, pow((max(color, vec3(0.0)) + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), color));
    }
    if (u_Textured == 1)
    {
        alpha *= texture(u_Texture, v_UV).r;
    }
    else if (u_Textured >= 2)
    {
        // GL_SRGB8_ALPHA8 decodes RGB to linear; alpha remains straight coverage.
        vec4 texel = texture(u_Texture, v_UV);
        if (u_Textured == 3)
        {
            float tone=dot(texel.rgb,vec3(.2126,.7152,.0722));
            vec3 ink=mix(vec3(.09,.12,.12),vec3(.73,.32,.16),smoothstep(.022,.19,tone));
            texel.rgb=mix(ink,vec3(.98,.87,.67),smoothstep(.19,.56,tone));
        }
        else if (u_ScenePass)
        {
            float peak = max(texel.r, max(texel.g, texel.b));
            float chroma = peak - min(texel.r, min(texel.g, texel.b));
            texel.rgb *= 1.0 + u_Emission * smoothstep(0.3, 0.8, peak) * smoothstep(0.08, 0.4, chroma);
        }
        else
        {
            texel.rgb = mix(texel.rgb * 12.92,
                1.055 * pow(max(texel.rgb, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055,
                step(vec3(0.0031308), texel.rgb));
        }
        color *= texel.rgb;
        alpha *= texel.a;
    }
    // Only the luminous surface is shaded here. The post pass creates its halo.
    // Apply emission after sRGB decoding, in linear HDR; keep coverage unchanged.
    if (u_ScenePass)
    {
        color *= 1.0 + max(v_Emission, 0.0);
    }
    FragColor = vec4(color, alpha);
}
