#version 330 core
in vec2 v_UV;
uniform sampler2D u_Source;
uniform int u_Mode; // 0: bright extraction, 1: separable Gaussian, 2: downsample
uniform vec2 u_Direction;
out vec4 FragColor;

vec3 brightPass(vec3 color)
{
    // Soft knee avoids sudden halos when a neon light crosses the threshold.
    float brightness = max(color.r, max(color.g, color.b));
    float soft = clamp(brightness - 0.6, 0.0, 0.8);
    soft = soft * soft / 1.6;
    return color * (max(brightness - 1.0, soft) / max(brightness, 0.0001));
}

void main()
{
    vec3 color = texture(u_Source, v_UV).rgb;
    if (u_Mode == 0)
    {
        // Extract before the 2x downsample so a thin light is not averaged below threshold.
        vec2 texel = 0.5 / vec2(textureSize(u_Source, 0));
        color = 0.25
                * (brightPass(texture(u_Source, v_UV + vec2(-texel.x, -texel.y)).rgb)
                    + brightPass(texture(u_Source, v_UV + vec2(texel.x, -texel.y)).rgb)
                    + brightPass(texture(u_Source, v_UV + vec2(-texel.x, texel.y)).rgb)
                    + brightPass(texture(u_Source, v_UV + vec2(texel.x, texel.y)).rgb));
    }
    else if (u_Mode == 1)
    {
        vec2 stepUV = u_Direction / vec2(textureSize(u_Source, 0));
        color *= 0.227027;
        color += texture(u_Source, v_UV + stepUV * 1.384615).rgb * 0.316216;
        color += texture(u_Source, v_UV - stepUV * 1.384615).rgb * 0.316216;
        color += texture(u_Source, v_UV + stepUV * 3.230769).rgb * 0.070270;
        color += texture(u_Source, v_UV - stepUV * 3.230769).rgb * 0.070270;
    }
    FragColor = vec4(color, 1.0);
}
