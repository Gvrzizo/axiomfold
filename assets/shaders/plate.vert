#version 300 es
precision highp float;
uniform mat4 uRays;
out vec3 vRay;

void main() {
    vec2 corner = vec2(gl_VertexID == 1 ? 3. : -1., gl_VertexID == 2 ? 3. : -1.);
    // Interpolate unnormalised rays. Their view-space depth is exactly one.
    vRay = mat3(uRays) * vec3(corner, 1.);
    gl_Position = vec4(corner, 0., 1.);
}
