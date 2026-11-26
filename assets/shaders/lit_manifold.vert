#version 300 es
precision highp float;

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in float a_cavityAO;

uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform mat4 u_normalMat;
uniform float u_curvatureK;

out vec4 v_cellPos;
out vec4 v_viewPos;
out vec3 v_normal;
out vec2 v_uv;
out float v_ao;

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
    v_uv = a_uv;
    v_ao = a_cavityAO;

    gl_Position = u_proj * viewPos;
}
