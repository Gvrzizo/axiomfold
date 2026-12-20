#version 300 es
precision highp float;

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in float a_cavityAO;
layout(location = 4) in float a_finish;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform mat4 u_normalMat;
uniform float u_curvatureK;
uniform mat4 u_cellToSun;
uniform bool u_usePalette;
uniform vec4 u_finishes[16]; // albedo and sheen, one flat value per triangle
flat out vec4 v_finish;
uniform vec4 u_sun;
uniform int u_lightCount;
uniform vec4 u_lightPosRange[4];
uniform vec4 u_lightColorIntens[4];
out vec3 v_bounce;

out vec4 v_cellPos;
out vec4 v_viewPos;
out vec3 v_normal;
out vec2 v_uv;
out float v_ao;
out vec3 v_shadow;

vec4 liftPointCK(float K, vec3 p) {
    float r2 = dot(p, p);
    float kr2 = K * r2;
    if (abs(kr2) <= 1e-5) {
        float sc = 1.0 - kr2 / 6.0 + (kr2 * kr2) / 120.0;
        float ck = 1.0 - 0.5 * kr2 + (kr2 * kr2) / 24.0;
        return vec4(p * sc, ck);
    }
    float r = sqrt(r2);
    if (K > 0.0) {
        float sk = sqrt(K);
        return vec4(p * (sin(sk * r) / (sk * r)), cos(sk * r));
    }
    float sk = sqrt(-K);
    return vec4(p * (sinh(sk * r) / (sk * r)), cosh(sk * r));
}

void main() {
    vec4 local4 = (abs(u_curvatureK) > 1e-5) ? liftPointCK(u_curvatureK, a_position)
                                             : vec4(a_position, 1.0);
    vec4 cellPos = u_model * local4;
    vec4 viewPos = u_view * cellPos;

    v_cellPos = cellPos;
    v_viewPos = viewPos;
    v_normal = normalize((u_normalMat * vec4(a_normal, 0.0)).xyz);
    // Soft fill from roof lights and reflected daylight, sampled at corners.
    // The historic, non-daylight rooms keep their per-pixel lighting.
    v_bounce = vec3(0.0);
    if (u_sun.w > 0.5) {
        for (int i=0; i<4; ++i) {
            if (i >= u_lightCount) break;
            vec3 toLight = u_lightPosRange[i].xyz - cellPos.xyz;
            float d = length(toLight);
            float k = max(0.0, 1.0 - d / max(0.1, u_lightPosRange[i].w));
            float wrap = clamp(0.48 + 0.52*dot(v_normal, toLight / max(0.05,d)), 0.0, 1.0);
            vec4 fill = u_lightColorIntens[i];
            v_bounce += fill.rgb * (wrap * k * k * fill.a);
        }
    }
    v_uv = a_uv;
    v_ao = a_cavityAO;
    v_finish = u_usePalette ? u_finishes[max(0, int(a_finish))] : vec4(0.0, 0.0, 0.0, -1.0);
    // Orthographic light, in the destination cell even for a scaled or mirrored portal view.
    v_shadow = (u_cellToSun * cellPos).xyz * 0.5 + 0.5;

    gl_Position = u_proj * viewPos;
}
