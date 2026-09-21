#version 330 core
in vec2 v_UV;
out vec4 FragColor;
uniform sampler2D u_Source;
uniform int u_Mode;
uniform vec2 u_Direction;

vec3 bright(vec3 c)
{
    float peak = max(c.r, max(c.g, c.b));
    // Ordinary surface colors (<= 1) never bloom. Roll in HDR emission gently.
    // Threshold 1.25 with a 0.25 soft knee, beginning at 1.0.
    float knee = clamp(peak - 1.0, 0.0, 0.5);
    float contribution = max(peak - 1.25, knee * knee);
    return c * contribution / max(peak, 0.0001);
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(u_Source, 0));
    vec3 result;
    if (u_Mode == 0)
    {
        // Extract before averaging so small flames survive half-resolution downsampling.
        result = bright(texture(u_Source, v_UV + texel * vec2(-0.5, -0.5)).rgb);
        result += bright(texture(u_Source, v_UV + texel * vec2(0.5, -0.5)).rgb);
        result += bright(texture(u_Source, v_UV + texel * vec2(-0.5, 0.5)).rgb);
        result += bright(texture(u_Source, v_UV + texel * vec2(0.5, 0.5)).rgb);
        result *= 0.25;
    }
    else
    {
        vec2 offset = texel * u_Direction;
        result = texture(u_Source, v_UV).rgb * 0.227027;
        result += texture(u_Source, v_UV + offset * 1.384615).rgb * 0.316216;
        result += texture(u_Source, v_UV - offset * 1.384615).rgb * 0.316216;
        result += texture(u_Source, v_UV + offset * 3.230769).rgb * 0.070270;
        result += texture(u_Source, v_UV - offset * 3.230769).rgb * 0.070270;
    }
    FragColor = vec4(result, 1.0);
}
