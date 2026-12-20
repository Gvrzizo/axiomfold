#include "EclipseWalk.h"

namespace {
class Gallery : public Walk {
public:
    using Walk::Walk;
    // Separate, adversarial walks. These are never spliced into the film.
    void contacts() {
        auto press = [&](double x, double z, int steps) {
            const double a=bearing(), length=std::hypot(x,z);
            platform::InputState in;
            in.moveX=float((x*std::cos(a)+z*std::sin(a))/length);
            in.moveY=float((x*std::sin(a)-z*std::cos(a))/length);
            for (int i=0;i<steps;++i) advance(in);
        };
        scene.reset(world,player);
        press(0,-1,830);
        check(feet().z< -7.9 && feet().z> -8.4,"slide past the handrail bend and stop at the bindings");
        to(-11.95,-7.5,0,0,1.);
        press(-.05,1,830);
        check(feet().z>38 && feet().z<44.5,"climb along the left rail over the last lip");

        scene.reset(world,player);
        to(-5.82,37.85,0,0,.55);
        to(-11.85,-5.2,0,0,11.);
        to(-10.70,-5.2,0,0,.5);
        press(0,-1,15);
        press(1,.55,60);
        check(feet().x< -9.5 && feet().z> -6.5,"cannot mount the lower transverse rail");
        to(-11.95,-7.5,0,0,1.4);
        to(-9.85,-7.5,0,0,.7);
        to(-9.85,-8.91,0,0,.6);
        press(-1,0,26);
        check(feet().x> -10.4,"left jamb");
        press(1,0,54);
        check(feet().x< -9.27,"right jamb");
        to(-9.85,-10,0,0,.6);
        to(-8.17,-10,0,0,.6);
        press(0,1,36);
        check(feet().z< -9.3,"window towards stairs");
        press(0,-1,44);
        check(feet().z> -10.7,"window towards city");
        press(1,0,450);
        check(feet().x>18 && feet().x<18.06,"eastern reveal");
        press(-1,0,490);
        check(feet().x> -12.03 && feet().x< -11.9,"western reveal");
        std::fprintf(stderr,"Handrails, both jambs, sills and end windows hold.\n");
    }

    void visit() {
        const auto origin=feet();
        check(std::abs(player.eyePositionInCell().y-5.84212)<1.e-4,"start eye");
        sample("00-opening",true);
        if (film) draw();
        pause(80);
        to(-9.82,38.30,.1084,-.1195,1.72);
        sample("01-silk",true);
        pause(36);
        to(-5.52,38.15,.11,-.14,1.45);
        to(-6.21,32.2,.112,-.18,1.7);
        sample("02-steps");
        to(-7.96,21.1,.188,-.122,3.15);
        sample("03-arch",true);
        pause(30);
        to(-9.39,10.4,.286,-.11,2.94);
        sample("04-city");
        to(-10.44,2.2,.485,-.165,2.28);
        sample("05-near");
        to(-11.85,-4.51,.715,-.258,1.95);
        sample("06-bands");
        to(-12.0,-7.43,.54,-.273,1.18);
        sample("07-binding");
        to(-9.85,-7.53,.38,-.132,1.08);
        sample("08-door");
        to(-9.82,-9.98,1.57,-.082,1.42);
        sample("09-enter",true);
        to(-3.19,-10.04,1.55,-.042,2.18);
        sample("10-windows");
        turn(.16,.17,1.02);
        sample("11-out");
        turn(1.57,-.086,1.12);
        to(8.5,-10.04,1.58,-.081,3.18);
        sample("12-aisle");
        to(12.94,-10.06,1.57,-.245,1.53);
        sample("13-end");
        to(13.72,-9.57,3.60,.328,1.70);
        sample("14-stair-view");
        to(12.80,-10.05,4.71,-.11,1.20);
        sample("15-look-back");
        to(-.3,-9.97,-1.58,-.03,3.61);
        sample("16-return");
        to(-9.77,-9.91,-1.72,-.116,2.6);
        turn(-3.12,-.105,1.05);
        sample("17-exit");
        to(-9.82,-7.48,-2.24,.02,1.);
        to(-12.04,-7.42,-3.22,.295,.95);
        sample("18-up");
        to(-10.48,1.91,3.00,.36,2.6);
        to(-8.76,15.72,3.02,.34,3.7);
        sample("19-climb");
        to(-5.77,38.13,3.03,.22,5.82);
        turn(math::kPi,.016,.72);
        sample("20-rear",true);
        turn(2.38,.26,.95);
        sample("20-arcade");
        turn(4.68,-.09,1.84);
        sample("21-west");
        to(origin.x,origin.z,2*math::kPi+.108396,-.119468,1.47);
        sample("22-home");
        pause(46);
        check((feet()-origin).length()<.002,"return to spawn from the bridge");
        std::fprintf(stderr,"Round trip complete, %d ticks at 60 Hz\n",tick);
    }
};

} // namespace

int main(int argc, char** argv) {
    Gallery walk(argc>1?argv[1]:"",argc>2 && std::string(argv[2])=="--film");
    walk.visit();
    if (argc==1) walk.contacts();
}
