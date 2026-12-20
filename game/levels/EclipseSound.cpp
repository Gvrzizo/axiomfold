#include "game/levels/EclipseSound.h"
#include "game/levels/Eclipse.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {
void EclipseSound::reset() {
    sound_.reset();
    s={};
}

void EclipseSound::step(const Eclipse& level,const PlayerController& body,double dt) {
    const auto& pose=body.capsule().pose;
    const auto id=pose.cell;
    const auto p=pose.frame.col(3).xyz();

    const auto near=[&](double x,double z,double size) {
        return float(1/(1+((p.x-x)*(p.x-x)+(p.z-z)*(p.z-z))/(size*size)));
    };
    bool inTower, onSpan, birds, court=false;
    float cloth;
    if(level.onBridges()) {
        const auto& c=level.crossing();
        bool top=id==c.top, under=id==c.bottom, pool=id==c.pool;
        inTower=id>=c.bays.front() && id<=c.bays.back();
        onSpan=id==c.span;
        birds=under && p.z< -3 && p.z> -23;
        s.wind=top?.065f:under?.142f:pool?.043f:id==c.window?.068f:onSpan?.055f:.022f;
        s.metal=onSpan?.015f:id==c.window?.011f*near(4,-34,13):0;
        cloth=top?near(-2.65,-19.2,4):under?near(2.65,-19.2,5):
              id==c.side?.19f*near(0,4,5):id==c.bays[4]?.25f*near(0,-3,3):0;
        s.stream=pool?.79f*near(-1,0,7):top?.18f+.47f*near(0,-35,6):
                 id==c.bays[0]?.72f*near(0,-3,4):id==c.bays[3]?.19f:0.f;
        s.drop-=dt;
        if(s.drop<=0 && s.stream>.1f) {
            float q=float(std::sin(s.clock*13.+.6*std::sin(s.clock*7)));
            sound_.strike({665+162*q,.020f*s.stream,.007f*s.stream,.014f*s.stream,.004f,.045f});
            s.drop=.073+.43*q*q;
        }
    } else {
        const auto& c=level.circuit();
        const bool east=id==c.right, high=id==c.upper;
        onSpan=id==c.span;
        court=id==c.hall.court;
        inTower=id==c.hall.a||id==c.hall.b||id==c.hall.c||id==c.hall.d;
        birds=court||high||east;
        // Wind dies inside the stone, the long bridge sings softly at the crossing.
        s.wind=inTower?.024f:court?.067f:high?.17f:.105f;
        s.metal=id==c.span?.019f:id==c.split.e?.016f*near(15,-34,16):0;
        if(id==0) s.metal=.004f*near(-5,-10,18);
        // Cloth is audible through the fifth bay, even on the short approach.
        cloth=id==0?near(-10,26,9)+near(-12,4,6):court?near(-2,-8,6):
            east?near(-3,-3,5):id==c.left?near(0,0,5):high?near(0,-11,6):
            id==c.hall.a?.72f:id==c.hall.d?.41f*near(0,-5,3):id==c.split.e?.60f*near(-2,3,6):0;
    }
    const bool turning=std::abs(s.angle-level.angle())>1e-8;
    s.drag=turning?.064f:0.f;
    if(turning && s.tick<=0) {
        sound_.strike({182.f+float(level.angle()*18),.06f,.034f,.10f,.006f,.067f});
        s.tick=.118;
    }
    s.tick-=dt;
    s.angle=level.angle();
    if(s.cell==id && body.capsule().grounded) s.travel+=(p-s.feet).length();
    if(s.travel>.98) {
        sound_.strike({onSpan?137.f:94.f,.096f,inTower?.016f:.007f,.118f,.003f,.043f});
        s.travel-=.98;
    }
    s.feet=p;
    s.cell=id;

    s.flap-=dt;
    if(s.flap<0) {
        if(cloth>.06f || court)
            sound_.strike({405,.002f,0,.21f*cloth+(court?.07f:0),.017f,.079f});
        s.flap=.19+.56*std::pow(std::sin(3.6*s.clock),2);
    }
    s.chirp-=dt;
    if(s.chirp<=0) {
        if(birds) sound_.strike({float(702+116*std::cos(s.clock*8)),0,.026f,.004f,.012f,.072f});
        s.chirp=std::sin(s.clock*3.21)>.12?.168:1.88+.65*std::cos(s.clock);
    }
}

void EclipseSound::mix(std::int16_t* pcm,std::size_t count) {
    const double dt=1./platform::Resonance::rate;
    for(std::size_t i=0;i<count;++i) {
        s.clock+=dt;
        s.seed=s.seed*1664525u+1013904223u;
        const float noise=(s.seed>>8)/8388608.f-1.f;
        s.high+=.11f*(noise-s.high);
        s.low+=.028f*(noise-s.low);
        s.gust+=.000041f*(noise-s.gust);
        s.air+=.00014f*(s.wind-s.air);
        s.ring+=.00014f*(s.metal-s.ring);
        s.axle+=.003f*(s.drag-s.axle);
        const float wind=s.air*std::clamp(.54f+42*s.gust,.16f,1.f)*(s.high-s.low);
        s.brook+=.00020f*(s.stream-s.brook);
        s.splash+=.43f*(noise-s.splash);
        const float water=s.brook*(.045f+std::abs(s.gust))*(s.splash-s.high);
        const double phase=s.clock*(math::kPi*2);
        const float drone=s.ring>1.e-6f?s.ring*float(std::sin(83*phase)+.55*std::sin(83.46*phase)+
                                                    .43*std::sin(172.3*phase)):0;
        const float creak=s.axle>1.e-6f?s.axle*float(s.high+std::sin(128*phase+.37*std::sin(9*phase))):0;
        pcm[i]=std::int16_t(std::clamp(pcm[i]+32767*(wind+drone+creak+water),-32000.f,32000.f));
    }
}
} // namespace axiom::game
