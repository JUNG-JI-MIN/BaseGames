#version 330 core
in vec4 v_Color;
layout(location = 0) out vec4 FragColor;
uniform bool u_Linearize;

void main()
{
    vec3 c = max(v_Color.rgb, vec3(0.0));
    if (u_Linearize)
    {
        // Authored colors are sRGB; values above one explicitly carry emission.
        vec3 base = min(c, vec3(1.0));
        vec3 low = base / 12.92;
        vec3 high = pow((base + 0.055) / 1.055, vec3(2.4));
        c = mix(low, high, step(vec3(0.04045), base)) + max(c - 1.0, 0.0);
    }
    FragColor = vec4(c, v_Color.a);
}
