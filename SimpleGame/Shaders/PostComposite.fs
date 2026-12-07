#version 330 core
in vec2 v_UV;
uniform sampler2D u_Scene;
uniform sampler2D u_Bloom;
uniform sampler2D u_Blur;
uniform float u_Exposure;
uniform float u_BloomStrength;
uniform float u_VignetteStrength;
uniform float u_BlurStrength;
uniform float u_Hurt;
out vec4 FragColor;

vec3 toneMap(vec3 x)
{
    // Fitted filmic curve, mapping a linear HDR scene to an SDR presentation.
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

vec3 linearToSRGB(vec3 c)
{
    return mix(c * 12.92, 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

void main()
{
    vec2 centered = (v_UV - 0.5) * 2.0;
    float radius = length(centered);
    float edge = smoothstep(0.55, 1.25, radius);
    vec3 scene = texture(u_Scene, v_UV).rgb;
    if (u_BlurStrength > 0.0)
    {
        scene = mix(scene, texture(u_Blur, v_UV).rgb, edge * u_BlurStrength);
    }
    if (u_BloomStrength > 0.0)
    {
        scene += texture(u_Bloom, v_UV).rgb * u_BloomStrength;
    }
    scene *= 1.0 - u_VignetteStrength * smoothstep(0.35, 1.35, radius);
    if (u_Hurt > 0.0)
    {
        // Damage reads at the screen rim only, so the arena center stays legible.
        float luma = dot(scene, vec3(0.2126, 0.7152, 0.0722));
        scene = mix(scene, vec3(0.62, 0.035, 0.05) * (0.35 + luma), smoothstep(0.5, 1.3, radius) * u_Hurt * 0.8);
    }
    vec3 display = linearToSRGB(toneMap(scene * u_Exposure));
    // Stable sub-LSB dither for fog gradients on 8-bit displays.
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    FragColor = vec4(clamp(display + (noise - 0.5) / 255.0, 0.0, 1.0), 1.0);
}
