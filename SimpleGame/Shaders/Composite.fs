#version 330 core
in vec2 v_UV;
out vec4 FragColor;
uniform sampler2D u_Scene;
uniform sampler2D u_Bloom;
uniform float u_Exposure;

void main()
{
    // All light spread comes from the filtered HDR pixels, not world-space glow discs.
    vec3 color = texture(u_Scene, v_UV).rgb + texture(u_Bloom, v_UV).rgb * 0.42;
    // Cool shadows, while emissive amber highlights keep their warmth.
    float shadow = 1.0 - smoothstep(0.02, 0.4, dot(color, vec3(0.2126, 0.7152, 0.0722)));
    color *= mix(vec3(1.0), vec3(0.96, 1.0, 1.04), shadow);
    color = 1.0 - exp(-max(color, vec3(0.0)) * u_Exposure);
    vec3 low = color * 12.92;
    vec3 high = 1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055;
    FragColor = vec4(mix(low, high, step(vec3(0.0031308), color)), 1.0);
}
