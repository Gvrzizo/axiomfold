#version 300 es
precision highp float;
in vec3 vPosition, vNormal;
in vec2 vUV;
flat in float vPigment;
layout(location=0) out vec4 pixel;
layout(location=1) out float viewId;
uniform float uView;
uniform bool uQuiet;
uniform vec4 uSeam;

// Integrated coverage of a stripe narrower than a pixel. Reserve alpha
// codes 8..255 (11..255 in the courtyard) for gilt on silk, leaving the other pigment IDs exact.
float gilding(float x, float width) {
    float k = max(fwidth(x),.0001);
    return clamp((width-abs(x))/k+.5, 0., min(1.,2.*width/k));
}

void main() {
    viewId=uView/255.;
    if(vPigment < 0.) {
        pixel=vec4(.5,.5,1.,0.);
        return;
    }
    // Keep ordinary perspective depth in every view. Clip only the part
    // of the destination that would protrude through the jamb.
    if(dot(vec4(vPosition,1.),uSeam)<-.0001) discard;
    vec3 n = vNormal;
    float m = vPigment;
    if (m == 6. || m == 7.) {
        n = cross(dFdx(vPosition), dFdy(vPosition));
        if (m==6.) {
            float x = abs(vUV.x - .5), y = vUV.y;
            float hem = max(gilding(y-.965,.006),gilding(y-.94,.003));
            float ornament = gilding(abs(y-.78)*6. + x-.194,.03);
            float trim=max(hem,max(ornament,gilding(x-.436,.015)));
            if(uQuiet) trim=max(gilding(y-.105,.012),gilding(y-.16,.009));
            m = uQuiet ? 11. + 244.*trim : 8. + 247.*trim;
        }
    }
    pixel = vec4(normalize(n)*.5+.5, m/255.);
}
