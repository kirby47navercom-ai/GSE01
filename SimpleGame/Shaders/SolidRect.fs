#version 330 core
in vec2 v_UV;
in vec4 v_Color;
in float v_Emission;
uniform sampler2D u_Texture;
uniform int u_Textured; // 0: geometry, 1: font mask, 2: sRGB image
uniform bool u_ScenePass;
uniform float u_Emission;
out vec4 FragColor;

void main()
{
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
    else if (u_Textured == 2)
    {
        // GL_SRGB8_ALPHA8 decodes RGB to linear; alpha remains straight coverage.
        vec4 texel = texture(u_Texture, v_UV);
        if (u_ScenePass)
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
