#version 300 es
precision highp float;

in vec4 v_cellPos;
in vec4 v_viewPos;
in vec3 v_normal;
in vec2 v_uv;
in float v_ao;

uniform vec3 u_baseColor;
uniform vec3 u_gridColor;
uniform vec3 u_emissiveColor;
uniform vec4 u_gridParams;     // x: spacing, y: lineWidth, z: gridStrength, w: metricScale
uniform vec3 u_materialParams; // x: specularStrength, y: shininess, z: unlit (1 or 0)
uniform float u_highlight;     // >0 cyan selection/grab rim & pulse

uniform vec3 u_ambientColor;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform float u_curvatureK;
uniform vec3 u_cameraPos;

uniform int u_lightCount;
uniform vec4 u_lightPosRange[4];    // xyz: cell pos, w: range
uniform vec4 u_lightColorIntens[4]; // rgb: color, a: intensity

out vec4 o_color;

float evalGridMask(vec2 metricUv, float spacing, float lineWidth) {
    vec2 scaled = metricUv / max(spacing, 1e-3);
    vec2 deriv = max(fwidth(scaled), vec2(1e-4));
    vec2 distToLine = abs(fract(scaled - 0.5) - 0.5);
    vec2 halfW = vec2(lineWidth * 0.5 / max(spacing, 1e-3));
    vec2 aa = smoothstep(halfW + deriv * 1.25, max(halfW - deriv * 0.5, vec2(0.0)), distToLine);
    return max(aa.x, aa.y);
}

void main() {
    // 1. Analytical anti-aliased isometric metric grid (zero texture, zero discard -> 100% PowerVR HSR!)
    vec2 scaledUv = v_uv * u_gridParams.w;
    float gridFactor = 0.0;
    if (u_gridParams.z > 0.001) {
        float major = evalGridMask(scaledUv, u_gridParams.x, u_gridParams.y);
        float minor = evalGridMask(scaledUv, u_gridParams.x * 0.25, u_gridParams.y * 0.55) * 0.35;
        gridFactor = clamp(max(major, minor) * u_gridParams.z, 0.0, 1.0);
    }
    vec3 albedo = mix(u_baseColor, u_gridColor, gridFactor);

    // 2. Unlit fast path (dashed outlines, portal emblems, beacons)
    vec3 litColor = albedo + u_emissiveColor;
    if (u_materialParams.z < 0.5) {
        vec3 N = normalize(v_normal);
        vec3 P = v_cellPos.xyz / max(abs(v_cellPos.w), 1e-5);
        vec3 V = normalize(u_cameraPos - P);

        // Hemispherical architectural sky/ground ambient modulated by baked vertex Cavity AO
        float hemi = 0.65 + 0.35 * N.y;
        vec3 totalLight = u_ambientColor * hemi * v_ao;
        vec3 totalSpec = vec3(0.0);

        for (int i = 0; i < 4; ++i) {
            if (i >= u_lightCount) {
                break;
            }
            vec3 Lvec = u_lightPosRange[i].xyz - P;
            float dist = length(Lvec);
            vec3 L = (dist > 1e-4) ? (Lvec / dist) : vec3(0.0, 1.0, 0.0);

            float range = max(u_lightPosRange[i].w, 0.5);
            float normD = clamp(dist / range, 0.0, 1.0);
            float windowAtten = (1.0 - normD * normD);
            windowAtten *= windowAtten;
            float atten = windowAtten / (1.0 + 0.09 * dist + 0.032 * dist * dist);

            float ndotl = max(dot(N, L), 0.0);
            vec3 radiance = u_lightColorIntens[i].rgb * (u_lightColorIntens[i].a * atten);
            totalLight += radiance * ndotl;

            if (ndotl > 0.0 && u_materialParams.x > 0.001) {
                vec3 H = normalize(L + V);
                float spec = pow(max(dot(N, H), 0.0), u_materialParams.y);
                totalSpec += radiance * (spec * u_materialParams.x);
            }
        }

        litColor = albedo * totalLight + totalSpec * v_ao + u_emissiveColor;

        // Interactive cyan selection / retinal-lock rim highlight
        if (u_highlight > 0.001) {
            float rim = pow(1.0 - clamp(abs(dot(N, V)), 0.0, 1.0), 2.2);
            vec3 cyanGlow = vec3(0.0, 0.90, 1.0) * (0.22 + 0.68 * rim) * u_highlight;
            litColor += cyanGlow;
        }
    }

    // 3. Smooth atmospheric depth fog
    float viewDist = length(v_viewPos.xyz / max(abs(v_viewPos.w), 1e-5));
    float fogFactor = 1.0 - exp(-pow(viewDist * u_fogDensity, 1.45));
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    vec3 finalRgb = mix(litColor, u_fogColor, fogFactor);

    // Subtle filmic shoulder to prevent harsh specular clipping on IPS panel
    finalRgb = finalRgb / (vec3(1.0) + finalRgb * 0.16);
    o_color = vec4(finalRgb, 1.0);
}
