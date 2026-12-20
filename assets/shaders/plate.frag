#version 300 es
precision highp float;
precision highp int;
uniform highp sampler2D uDepth, uNormal, uViews;
uniform highp sampler2DShadow uShadow;
uniform mat4 uLight;
uniform vec3 uEye, uDirection, uCenter;
uniform vec4 uDisc;
uniform vec3 uSecondCenter;
uniform vec2 uSecondHalf;
uniform vec2 uHalf, uClip;
uniform float uTime;
uniform int uStyle, uLens;
uniform bool uQuiet;
uniform float uView;
in vec3 vRay;
out vec4 pixel;

const int DAY = 0, NIGHT = 1, CUT = 2, MIXED = 3;
const vec3 ink = vec3(.05,.074,.19), paper = vec3(1.,.961,.783), red = vec3(1.,.185,.085);
float sat(float t) { return clamp(t, 0., 1.); }

float noiseAt(vec2 p) {
    vec3 q = fract(p.xyx * vec3(.1031,.103,.0973));
    q += dot(q, q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}

float distanceZ(float depth) {
    return uClip.x * uClip.y / mix(uClip.y, uClip.x, depth);
}

// Only the segment from the observer to the first hit can pierce the print.
// Test in homogeneous coordinates, including at glancing angles and behind it.
bool throughWindow(float d, vec3 center, vec2 bounds) {
    float z = uEye.z - center.z;
    vec2 offset = (uEye.xy - center.xy) * (-vRay.z) + vRay.xy*z;
    return z*vRay.z < 0. && abs(z) < abs(vRay.z)*d &&
           all(lessThan(abs(offset), abs(vRay.z)*bounds));
}

// The well is horizontal. Only the part of a ray above its final cornice
// acquires the night engraving. The same rule applies to the vertical frames.
bool engraved(float d) {
    if(uLens==0 || uLens==8) return false;
    if(uLens==7) {
        // The sill belongs to the night gallery. Its southern face opens
        // to the white return walk. Both sides see one continuous railing.
        if(uEye.z<uSecondCenter.z && vRay.z>0. &&
           throughWindow(d,uSecondCenter,uSecondHalf)) return false;
        if(uEye.z==uCenter.z) return vRay.z<0.;
        bool crossed=throughWindow(d,uCenter,uHalf);
        return uEye.z<uCenter.z ? !crossed : crossed;
    }
    if(uLens==3) {
        float h=uCenter.y-uEye.y;
        return h>0. && vRay.y*d>h &&
               all(lessThan(abs((uEye.xz-uCenter.xz)*vRay.y+vRay.xz*h),uHalf*vRay.y));
    }
    if(uLens==5) return true;
    if(uLens==4) {
        vec3 p=uEye+d*vRay;
        if(p.z>uCenter.z) return p.x<8.32 && p.x> -8.1 && p.z<5.25 && p.z> -3.26;
    }
    bool beyond=throughWindow(d,uCenter,uHalf);
    // The crown walk continues through its own frame. After crossing,
    // only rays looking back out of that opening see the day side.
    if((uLens==1 || uLens==6) && uEye.z<=uCenter.z) {
        if(uEye.z==uCenter.z) return vRay.z<0.;
        return !beyond;
    }
    if(uLens==2) return !(vRay.z>0. && (beyond || throughWindow(d,uSecondCenter,uSecondHalf)));
    return beyond && vRay.z<0.;
}

float lightAt(vec3 p, vec3 n) {
    vec3 uv = (uLight * vec4(p + n*.026, 1.)).xyz*.5+.5;
    if (any(greaterThan(abs(uv-.5), vec3(.499)))) return 1.;
    // The same hardware-filtered D16 comparison map as the ordinary daylight path.
    return smoothstep(.22,.72,texture(uShadow, vec3(uv.xy, uv.z-.000055)));
}

// Silhouette, contact, crease. Compare relative eye depth, normal and pigment.
vec3 edge(ivec2 ij, ivec2 limit, float d, vec4 id) {
    ivec2 c = clamp(ij, ivec2(0), limit);
    float delta = distanceZ(texelFetch(uDepth, c, 0).r)/d - 1.;
    vec4 diff = texelFetch(uNormal, c, 0) - id;
    float crease = max(step(.0289,dot(diff.xyz,diff.xyz)), step(.002,abs(diff.a)));
    return vec3(smoothstep(.022,.080,delta), smoothstep(.055,.16,-delta),
                (1.-smoothstep(.015,.035,abs(delta)))*crease);
}

float stripe(float x, float halfWidth, float aa) {
    return 1. - smoothstep(halfWidth-aa*.52, halfWidth+aa*.52, abs(x));
}

float hatch(float phase, float width, float footprint) {
    // Fade into the mean ink coverage before the grid undersamples.
    float k = max(footprint,.005);
    return mix(stripe(fract(phase)-.5,width,k), width*1.3, smoothstep(.31,.72,k));
}

vec3 skyColor(vec3 r, vec2 sky, float a, float aa, float disc, bool night) {
    vec3 col = mix(vec3(1.,.85,.60), vec3(.039,.662,.773), sat(.42+1.85*r.y));
    col = mix(col, vec3(.043,.222,.495), smoothstep(.19,.46,r.y));
    col = mix(col, paper, .38*exp(-a*.6));
    vec3 glow = paper;
    if (night) {
        // Continue the star field behind the viewer. Put each direction
        // on its dominant cube face so no projection diverges at the horizon.
        vec3 v = abs(r);
        vec2 uv = v.z >= max(v.x,v.y) ? r.xy/v.z : v.x>v.y ? r.zy/v.x : r.xz/v.y;
        vec2 star = uv*105., st = fract(star)-.5;
        float seed = noiseAt(floor(star));
        float stars = smoothstep(.906,.996,seed) * exp(-dot(st,st)*70.) *
                      (.77+.23*sin(uTime*1.8+seed*450.));
        glow = vec3(1.,.658,.31);
        col = mix(vec3(.24,.23,.41),vec3(.015,.034,.098),sat(.5+1.6*r.y)) +
              glow*stars + vec3(.21,.1,.12)*exp(-a*1.1);
    }
    if (uQuiet) {
        if (!night) {
            float skyHeight=uLens==8 ? abs(r.y) : r.y;
            col=mix(vec3(1.,.894,.69),vec3(.46,.813,.836),smoothstep(-.13,.21,skyHeight));
            col=mix(col,vec3(.10,.411,.652),smoothstep(.14,.92,skyHeight));
        } else {
            col=mix(vec3(.055,.083,.20),col,.52);
            col+=glow*stripe(a-1.065,.004,aa)*.82;
        }
        return mix(col,night ? vec3(1.,.913,.67) : vec3(1.,.45,.10),disc);
    }
    if (a < 1.46) {
        float halos = stripe(a-1.06,.003,aa) + stripe(a-1.098,.0022,aa) +
                      stripe(a-1.42,.0017,aa);
        float tick = smoothstep(.73,.94,cos(atan(sky.y,sky.x)*120.))*stripe(a-1.135,.021,aa);
        col += glow*(halos+tick)*(night ? .84 : .74);
    }
    vec3 sun = night ? vec3(1.,.935,.653) :
               mix(vec3(1.,.13,.06),vec3(1.,.52,.16),sat(.56+sky.y*4.1));
    return mix(col, sun, disc);
}

vec3 inkSurface(ivec2 ij, ivec2 limit, float d, vec4 id, vec3 p, vec3 n, float m,
                bool night, vec3 lines) {
    vec3 left  = edge(ij+ivec2(-1,0),limit,d,id);
    vec3 up    = edge(ij+ivec2(0, 1),limit,d,id);
    vec3 right = edge(ij+ivec2(1, 0),limit,d,id);
    vec3 down  = edge(ij+ivec2(0,-1),limit,d,id);
    vec3 edges = max(max(left,right),max(up,down));

    bool scarlet = m==2. || m==6., blue = m==1. || m==4.;
    float lit = dot(n,uDirection);
    if (m==6.) lit = abs(lit);
    float litMask = m==6. ? smoothstep(.38,.54,lit) : (lit>.065 ? lightAt(p,n) : 0.);
    // A second, soft sky below the girders keeps the inverted face legible.
    bool under=uLens==8 && p.y<-.5;
    if(under) {
        lit = dot(n,vec3(.62,-.73,-.36));
        litMask=smoothstep(.11,.23,lit);
    }
    float side = sat(.65+n.x*.36+n.y*.45+n.z*.2);
    float high = sat((p.y+24.)*.024);
    float fog = smoothstep(34.,135.,length(p-uEye));
    vec3 color, darkLine, lightLine;
    if (night) {
        vec3 shadow = mix(vec3(.025,.037,.103),vec3(.04,.11,.217),side);
        vec3 light = mix(vec3(.075,.092,.193),vec3(.132,.188,.329),side);
        color = mix(shadow,light,litMask)*(blue ? .64 : 1.);
        color += vec3(.77,.54,.286)*(.70+.3*side)*
                 dot(lines,vec3(.146,.063*(1.-side),.271*litMask))*(uQuiet?.36:1.);
        if (scarlet) color = mix(vec3(.54,.04,.108),vec3(.99,.332,.093),sat(.34*side+.8*litMask));
        if (m==5.) color = vec3(.86,.50,.235);
        if (m==3.) color = vec3(.95,.596,.205);
        darkLine = vec3(.989,.613,.249);
        lightLine = vec3(1.,.89,.574);
    } else {
        float bounce = .28+.72*(1.-high);
        vec3 shadow = mix(vec3(.053,.078,.24),vec3(.258,.271,.651),
                          high*.38+side*.38+bounce*.24);
        shadow = mix(shadow,vec3(.57,.235,.413),.36*(1.-high)*side);
        vec3 light = mix(vec3(1.,.532,.238),vec3(1.,.963,.769),sat(.085+lit*1.26+n.y*.24));
        if (n.z>.8) light = mix(vec3(1.,.65,.342),vec3(1.,.922,.684),high);
        if (blue) {
            light = mix(vec3(.09,.124,.45),vec3(.196,.268,.76),sat(.4+abs(.4*n.y)+n.z*.12));
            shadow = mix(vec3(.034,.036,.137),vec3(.116,.133,.373),high);
        }
        if (m==5.) { light=paper; shadow=vec3(.70,.30,.189); }
        if (m==4.) { light=ink; shadow=ink*.57; }
        if (scarlet) {
            light = mix(vec3(.97,.078,.052),vec3(1.,.422,.107),sat(lit));
            shadow = mix(vec3(.52,.027,.142),vec3(.98,.088,.039),side*.85+max(lit,0.)*.13);
        }
        if (m==3.) { light=vec3(1.,.922,.515); shadow=vec3(.92,.485,.215); }
        if (m==0. && p.z>6.) light=mix(light,vec3(1.,.633,.286),sat((4.-p.y)*.085)*.26);
        float hatchInk = (.145*lines.x+.050*lines.y)*(1.-.75*fog);
        color = mix(shadow*(1.-hatchInk),light,litMask);
        if (m==6.) color = mix(shadow,light,.08+.9*smoothstep(.35,.84,lit));
        darkLine = ink;
        lightLine = mix(vec3(.94,.44,.21),paper,side);
    }
    if (uQuiet && night) {
        color=mix(color,vec3(.048,.081,.195),.14);
        darkLine=vec3(.74,.48,.267);
        lightLine=vec3(1.,.843,.503);
        if(blue) color+=vec3(.02,.042,.14);
        if(m==3.) color=vec3(.93,.674,.335);
    }
    if(uQuiet && !night && m==0.) {
        vec3 sunstone=mix(vec3(1.,.838,.59),vec3(1.,.979,.837),sat(.18+.85*lit+.21*abs(n.y)));
        vec3 shade=mix(vec3(.12,.187,.50), vec3(.30,.416,.792),side);
        color=mix(shade*(1.-.064*lines.x),sunstone,litMask);
    }
    if (m==6.) {
        vec3 gilt = night ? vec3(.95,.596,.205) :
                    mix(vec3(.92,.485,.215),vec3(1.,.922,.515),litMask);
        color = mix(color,gilt,uQuiet ? (id.a*255.-11.)/244. : (id.a*255.-8.)/247.);
    }
    if(m==8.) {
        // Ripples in world metres, fading with distance before they alias.
        float phase=dot(p.xz,vec2(1.6,14.))+1.37*sin(p.x*3.2+uTime*.7)+uTime;
        float shine=smoothstep(.78,.998,sin(phase))*smoothstep(.4,.9,cos(2.2*p.x-p.z-uTime*.59));
        color=mix(vec3(.061,.305,.47),vec3(.32,.754,.763),litMask*.72+.17);
        color+=vec3(.39,.33,.205)*shine*(1.-smoothstep(10.,31.,d));
        if(night) color*=vec3(.5,.33,.42);
    }
    if(m==9.) color=mix(vec3(.978,.833,.591),vec3(1.,.989,.864),sat(.51+.51*lit+.2*abs(n.y)));
    if(m==10.) color=vec3(.113,.248,.72);
    float stroke = sat(edges.x+(m==6. ? 0. : edges.z*(night ? .87 : .64)));
    if(uQuiet) stroke*=m==9. ? .24 : night ? .775 : .55;
    vec3 line = mix(darkLine,lightLine,(night ? .47 : .06)+.52*max(up.x,right.x));
    color = mix(color,line,stroke*(1.-.5*fog))*(1.-.16*edges.y);
    float pool = smoothstep(5.,46.,-p.y);
    float mist = 1.-(1.-fog*.91)*(1.-pool*.98);
    vec3 haze = night ? mix(vec3(.112,.139,.298),vec3(.04,.058,.19),pool) :
                        mix(vec3(1.,.861,.683),vec3(.31,.411,.857),pool);
    if(uLens==8) {
        mist=1.-(1.-smoothstep(29.,94.,length(p-uEye))*.91)*(1.-smoothstep(7.,41.,-p.y)*.94);
        haze=mix(vec3(1.,.867,.66),vec3(.62,.827,.87),pool);
    }
    return mix(color,haze,mist);
}

void main() {
    ivec2 ij = ivec2(gl_FragCoord.xy), size = textureSize(uDepth,0);
    if(abs(texelFetch(uViews,ij,0).r*255.-uView)>.4) discard;
    float depth = texelFetch(uDepth,ij,0).r, d = distanceZ(depth);
    vec4 id = texelFetch(uNormal,ij,0);
    float m = floor(id.a*255.+.5);
    if (m>=(uQuiet ? 11. : 8.)) m=6.;
    vec3 n = normalize(id.rgb*2.-1.);
    vec3 r = normalize(vRay), p = uEye + vRay*d;
    vec2 sky = r.z<-.05 && uDisc.x<4. ? r.xy/(-r.z)-uDisc.xy : vec2(20.);
    // Only the long aperture carries the solar engraving. There is no
    // second, pale sun on the exterior stairs or behind the near parapet.
    if(uLens==7 && uStyle==MIXED && !throughWindow(d,uSecondCenter,uSecondHalf))
        sky=vec2(20.);
    float a = length(sky)/uDisc.z;
    float aa = 1.09/(float(size.y)*uDisc.z);
    float disc = 1.-smoothstep(1.-aa,1.+aa,a);
    bool framed = uStyle==MIXED && engraved(d);
    bool night = uStyle==NIGHT || framed;
    bool remote = p.z < uDisc.w;
    if(uLens==7) remote=remote && vRay.z<0. && throughWindow(d,uSecondCenter,uSecondHalf);
    bool cut = uStyle==CUT || (framed && a<=1. && remote);
    bool empty = depth==1.;

    // Use world coordinates for the screen of engraved strokes. Derivatives
    // happen before branching, including across silhouettes and the solar limb.
    vec2 plane = abs(n.y)>.6 ? vec2(p.x,-p.z) : (abs(n.z)>.6 ? p.xy : vec2(-p.z,p.y));
    vec3 grid = vec3(dot(plane,vec2(.95,-.6))*4., dot(plane,vec2(.67,.84))*3.,
                     (plane.x+.41*plane.y)*1.86);
    vec3 span = fwidth(grid);
    vec3 color;
    if (cut) {
        if (empty) {
            vec3 solar = mix(vec3(.965,.085,.071),vec3(1.,.305,.095),sat(.50+sky.y*4.21));
            color = mix(vec3(.98,.918,.783),solar,disc);
        } else {
            bool scarlet = m==2. || m==6.;
            color = scarlet ? red : ink*.62;
            if (uStyle==CUT && !scarlet && p.z > -12. && (n.y>.66 || m==3.))
                color = vec3(.99,.908,.753);
        }
    } else {
        if (empty) color = skyColor(r,sky,a,aa,disc,night);
        else if (m==7.) color = night ? paper : ink;
        else {
            vec3 lines = vec3(hatch(grid.x,.115,span.x), hatch(grid.y,.095,span.y),
                              night ? hatch(grid.z,.105,span.z) : 0.);
            color = inkSurface(ij,size-1,d,id,p,n,m,night,lines);
        }
        color += night ? vec3(.115,.052,.008)*exp(-a*1.3) :
                         vec3(.127,.058,.011)*exp(-a*1.19);
    }
    color += (noiseAt(gl_FragCoord.xy)-.5)*(cut ? .035 : uQuiet ? .032 : .052);
    pixel = vec4(color,1.);
}
