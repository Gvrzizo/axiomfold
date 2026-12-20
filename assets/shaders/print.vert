#version 300 es
precision highp float;
layout(location=0) in vec3 a_position;
layout(location=1) in vec3 a_normal;
layout(location=2) in vec2 a_uv;
layout(location=3) in float a_phase;
layout(location=4) in float a_finish;
uniform mat4 uVP, uModel;
uniform float uTime, uPigment;
out vec3 vPosition, vNormal;
out vec2 vUV;
flat out float vPigment;

void main() {
    vec3 p = a_position;
    float m = uPigment < 0.0 ? a_finish : uPigment;
    float q = a_uv.x, t = a_uv.y;
    if (uPigment < -1.5) {
        vec2 corner=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
        gl_Position=vec4(corner,1.,1.);
        vPigment=-2.;
        vPosition=vec3(0.);
        vNormal=vec3(0.,0.,1.);
        vUV=vec2(0.);
        return;
    }
    if (m == 6.) {
        // The hoist is fixed. Two waves travel down the cloth with different
        // velocities. Width-dependent phase keeps the folds three dimensional.
        float a = abs(a_phase) - 1.38*uTime + t*8. + q*.92;
        float b = abs(a_phase)*3. - 2.11*uTime + t*16. - 1.3*q;
        if (a_phase < -30.) {
            // Both tails of the same standard hang clear of the coping.
            p.x -= t*(.36+.26*sin(a)+.12*cos(b));
            p.z += t*t*(.75+.53*sin(a)+.23*cos(b));
            p.y += t*t*(.30+.20*cos(a)+.12*sin(b));
        } else {
            p.z += t*(.63*sin(a) + .24*cos(b) + .10*sin(q*13.+t*3.-uTime) + .7);
            // The updraft between the two upper hoists has little lateral drift.
            float drift=.9*sin(a)+.24*cos(b)+.26*cos(q*4.5+t);
            p.x += t*t*(a_phase<0. ? .21+.46*drift : 1.95+drift);
            p.y += t*t*(.45 + .47*cos(a) + .16*sin(b) + .38*q);
        }
    } else if (m == 7.) {
        // In the well the low flock also casts a moving shadow, using
        // exactly the same vertex motion and the courtyard light.
        bool shade=a_phase < -256.;
        float phase=shade ? a_phase+512. : a_phase;
        float time = uTime*.46;
        p.x += (phase<0. ? 1.43 : 7.2)*sin(.38*time + phase*.025);
        p.y += .7*cos(time*.96+phase) + q*.32*sin(uTime*6.2 + phase*3.);
        p.z -= (phase<0. ? .8 : 3.)*cos(time*.46 + phase*.02);
        if (shade) {
            p.xz -= p.y*vec2(.654,.315)/.691;
            p.y=.003;
        } else if (phase<0.) m=3.;
    }
    vPosition = (uModel*vec4(p,1.)).xyz;
    vNormal = mat3(uModel)*a_normal;
    vUV = a_uv;
    vPigment = m;
    gl_Position = uVP * vec4(p, 1.);
}
