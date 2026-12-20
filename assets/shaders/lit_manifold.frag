#version 300 es
precision highp float;
precision highp int;

in vec4 v_cellPos;
in vec4 v_viewPos;
in vec3 v_normal;
in vec2 v_uv;
in float v_ao;
in vec3 v_shadow;
flat in vec4 v_finish;
in vec3 v_bounce;
uniform vec4 u_contacts[6];
uniform int u_contactCount;

uniform vec3 u_baseColor;
uniform vec3 u_gridColor;
uniform vec3 u_emissiveColor;
uniform vec4 u_gridParams;     // x: spacing, y: lineWidth, z: gridStrength, w: metricScale
uniform vec4 u_materialParams; // specular strength, exponent, unlit flag, optional ocean radius
uniform float u_highlight;     // Legacy selection in the prologue
uniform vec4 u_feedback;       // Tint and strength, shared by every view of the entity
uniform vec4 u_sun;            // xyz normalized cell-space direction, w daylight enabled
uniform bool u_drawing;
uniform highp sampler2DShadow u_shadowMap;
uniform float u_shadowTexel;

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
    vec2 aa = 1.0 - smoothstep(max(halfW - deriv * 0.5, vec2(0.0)), halfW + deriv * 1.25, distToLine);
    return max(aa.x, aa.y);
}

float sunVisibility() {
    if (u_shadowTexel == 0.0 || any(greaterThan(abs(v_shadow - 0.5), vec3(0.5)))) return 1.0;
    // Rotate four bilinear comparisons off-grid to soften diagonal shadow edges.
    vec3 d = vec3(0.69, 0.28, 0.0) * u_shadowTexel;
    vec3 e = vec3(-d.y, d.x, 0.0);
    return 0.25 * (texture(u_shadowMap, v_shadow + d) + texture(u_shadowMap, v_shadow - d) +
                   texture(u_shadowMap, v_shadow + e) + texture(u_shadowMap, v_shadow - e));
}

float contactShade(vec3 p) {
    float shade = 0.0;
    for (int i=0; i<3; ++i) {
        if (i >= u_contactCount) break;
        vec4 a = u_contacts[2*i], b = u_contacts[2*i+1];
        float h = (a.z - p.y) / a.w;
        if (h < -0.045 || h > 3.0) continue;
        vec2 d = p.xz - a.xy;
        vec2 q = abs(vec2(dot(d, b.xy), dot(d, vec2(-b.y,b.x)))) - b.zw;
        float edge = max(q.x, q.y) / a.w;
        float width = 0.08 + 0.145 * max(0.0, h);
        float penumbra = 1.0 - smoothstep(-width, 1.7 * width, edge);
        shade = max(shade, penumbra * (1.0-smoothstep(0.8,3.0,h)) / (1.0+1.5*max(h,0.0)));
    }
    return shade;
}

vec3 daySurface(vec3 albedo, vec3 N, vec3 V, float sheen) {
    float lambert = max(dot(N, u_sun.xyz), 0.0);
    float sun = lambert > 0.0 ? sunVisibility() : 0.0;
    float ao = mix(0.16, 1.0, clamp(v_ao, 0.0, 1.0));
    if (u_drawing) {
        // Low-contrast paper wash leaves room for depth-tested structural lines.
        float wash = 0.74 + 0.065*N.y + 0.09*lambert*sun + 0.11*ao;
        return vec3(1.0, 0.995, 0.965) * wash;
    }
    if (u_materialParams.z > 0.5) return albedo + u_emissiveColor;

    // A cool vault over a warmer ground bounce. Inputs and output use the same
    // display-referred palette as OBJ export and the default SDL framebuffer.
    vec3 bounce = mix(vec3(0.78, 0.76, 0.76), vec3(0.94, 0.99, 1.03), 0.5 + 0.5*N.y);
    vec3 diffuse = (u_ambientColor * bounce + v_bounce) * ao;
    diffuse += vec3(0.87, 0.67, 0.44) * (lambert * sun);
    if (u_contactCount > 0 && N.y > 0.55)
        diffuse *= vec3(1.0) - vec3(0.48, 0.43, 0.35) * contactShade(v_cellPos.xyz);
    vec3 color = albedo * diffuse + u_emissiveColor;
    if (sheen > 0.001) {
        vec3 H = normalize(u_sun.xyz + V);
        float spec = pow(max(dot(H, N), 0.0), max(1.0, u_materialParams.y));
        color += vec3(1.0, 0.90, 0.72) * (spec * sheen * sun);
        // Broad reflected band of pale horizon on polished surfaces.
        float reflectedY = reflect(-V, N).y;
        float sky = smoothstep(-0.22, 0.13, reflectedY);
        float horizon = 1.0 - smoothstep(0.0, 0.18, abs(reflectedY - 0.05));
        vec3 reflection = sky*vec3(0.21, 0.29, 0.39) + horizon*vec3(0.44, 0.42, 0.32);
        color += reflection * (sheen * ao);
    }
    // Preserve shadow colours and ease only the brightest values into white.
    vec3 excess = max(color - 0.81, 0.0);
    return min(color, 0.81) + 0.19 * excess / (0.19 + excess);
}

void main() {
    // Analytical anti-aliased metric grid.
    vec2 scaledUv = v_uv * u_gridParams.w;
    float gridFactor = 0.0;
    if (u_gridParams.z > 0.001) {
        float major = evalGridMask(scaledUv, u_gridParams.x, u_gridParams.y);
        float minor = evalGridMask(scaledUv, u_gridParams.x * 0.25, u_gridParams.y * 0.55) * 0.35;
        gridFactor = clamp(max(major, minor) * u_gridParams.z, 0.0, 1.0);
    }
    vec3 albedo = mix(u_baseColor, u_gridColor, gridFactor);

    if (u_sun.w > 0.5) {
        vec3 N = normalize(v_normal);
        vec3 eye = u_cameraPos - v_cellPos.xyz;
        vec3 V = normalize(eye);
        vec4 finish = v_finish.a < 0.0 ? vec4(albedo, u_materialParams.x) : v_finish;
        vec3 color = daySurface(finish.rgb, N, V, finish.a);
        if (u_feedback.a > 0.0) {
            float rim = 1.0 - clamp(abs(dot(N, V)), 0.0, 1.0);
            // Polished fittings catch most of the glint. On the darker frame it
            // stays at the edges so the moving handle retains its silhouette.
            float polish = u_drawing ? 0.38 : smoothstep(0.14, 0.39, finish.a);
            float face = mix(0.12, 0.86, polish);
            color = mix(color, u_feedback.rgb, u_feedback.a * mix(face, 1.0, rim*rim));
        }
        // Use the virtual eye's cell-space distance so scale portals do not rescale the haze.
        float haze = length(eye) * u_fogDensity;
        float fog = 1.0 - exp(-haze * sqrt(haze));
        color = mix(color, u_fogColor, fog);
        if (u_materialParams.w > 0.0) {
            // Match the sky shader's lower hemisphere exactly at the outer edge.
            // The mesh stays opaque, including when observed through a portal.
            float radius = length(v_cellPos.xz) / u_materialParams.w;
            vec3 seaMist = mix(u_fogColor, vec3(0.54, 0.71, 0.78), smoothstep(0.0, 0.44, V.y));
            color = mix(color, seaMist, smoothstep(0.26, 1.0, radius));
        }
        o_color = vec4(color, 1.0);
        return;
    }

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
