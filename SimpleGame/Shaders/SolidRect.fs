#version 330 core
in vec4 v_Color;
in vec2 v_Pixel;
flat in float v_ReceiveEnvironment;
layout(location = 0) out vec4 FragColor;
uniform bool u_Linearize;
uniform bool u_WorldPass;
uniform vec2 u_Viewport;
uniform vec3 u_WorldLight;
uniform vec3 u_FogColor;
// Camera tile coordinates, zoom, and a slowly advancing periodic wind phase.
uniform vec4 u_FogTransform;
uniform float u_FogDensity;
uniform int u_LightCount;
uniform vec4 u_Lights[12];

vec3 toLinear(vec3 c)
{
    vec3 low = c / 12.92;
    vec3 high = pow((c + 0.055) / 1.055, vec3(2.4));
    return mix(low, high, step(vec3(0.04045), c));
}

vec3 toDisplay(vec3 c)
{
    vec3 low = c * 12.92;
    vec3 high = 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
    return mix(low, high, step(vec3(0.0031308), c));
}

void main()
{
    vec3 c = max(v_Color.rgb, vec3(0.0));
    bool environment = u_WorldPass && v_ReceiveEnvironment > 0.5;
    if (u_Linearize || environment)
    {
        // Authored colors are sRGB; values above one explicitly carry emission.
        vec3 base = min(c, vec3(1.0));
        vec3 emission = max(c - 1.0, 0.0);
        c = toLinear(base);
        if (environment)
        {
            // Deeper earth pigments and slightly muted cloth replace the washed-out palette.
            float luminance = dot(c, vec3(0.2126, 0.7152, 0.0722));
            c = pow(mix(vec3(luminance), c, 0.82), vec3(1.08)) * vec3(0.94, 0.90, 0.79);
            vec3 light = u_WorldLight;
            float night = 1.0 - clamp(u_WorldLight.g, 0.0, 1.0);
            for (int i = 0; i < u_LightCount; ++i)
            {
                vec2 delta = (v_Pixel - u_Lights[i].xy) / vec2(1.0, 0.65);
                float falloff = max(0.0, 1.0 - length(delta) / u_Lights[i].z);
                light += vec3(1.20, 0.60, 0.20) * falloff * falloff * u_Lights[i].w * (0.2 + night);
            }
            c *= light;
            c += emission;

            vec2 pixel = (v_Pixel - u_Viewport * vec2(0.5, 0.54)) / u_FogTransform.z;
            vec2 tile =
                vec2(pixel.x / 64.0 + pixel.y / 32.0, -pixel.x / 64.0 + pixel.y / 32.0) + u_FogTransform.xy;
            vec2 field = tile * (6.28318530718 / 512.0);
            float wind = u_FogTransform.w;
            float mist = 0.5 + 0.5 * sin(field.x * 17.0 + field.y * 11.0 + wind) *
                                   cos(field.y * 23.0 - field.x * 9.0 - wind * 2.0);
            float distanceFade = 1.0 - smoothstep(0.05, 0.95, v_Pixel.y / u_Viewport.y);
            float fog = u_FogDensity * (0.35 + mist * 0.9) * (0.5 + distanceFade * 1.5);
            // Preserve the warm cores of fires and windows through the thin mist.
            fog *= 1.0 - clamp(max(emission.r, max(emission.g, emission.b)), 0.0, 1.0) * 0.8;
            c = mix(c, toLinear(u_FogColor), clamp(fog, 0.0, 0.3));
        }
        else
        {
            c += emission;
        }
        if (!u_Linearize)
        {
            c = toDisplay(c);
        }
    }
    FragColor = vec4(c, v_Color.a);
}
