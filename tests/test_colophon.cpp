#include "EclipseRoute.h"

namespace {
// All positions are walking goals in their own floor chart. Only the
// controller can cross the boundary. No view or body pose is written.
const Path ascent{
    {0,-9.82,38.30,.108,-.119,"silk"},{0,-5.52,38.15,.11,-.14},
    {0,-6.21,32.2,.11,-.18},{0,-7.96,21.1,.188,-.122,"steps"},
    {0,-9.39,10.4,.286,-.11},{0,-10.44,2.2,.485,-.165},
    {0,-11.85,-4.51,.715,-.258,"bands"},{0,-12,-7.43,.54,-.273},
    {0,-9.85,-7.53,.38,-.132},{0,-9.82,-9.98,1.57,-.082,"enter"},
    {0,-3.19,-10.04,1.55,-.042,"hall"},{0,-3.19,-10.04,.16,.17,"out"},
    {0,-3.19,-10.04,1.57,-.08},{0,12.94,-10.06,1.57,-.09,"end"},
    {0,17.53,-10,1.57,-.05,"slit"},{0,17.53,-7.65,pi,-.17},
    {0,16.43,-7.33,-2.3,-.14},{0,16.43,-5.67,pi,-.06},
    {1,-12,.09,1.57,-.08,"bend"},{1,-9,.05,1.53,-.04},
    {1,-2.9,0,-.03,.03,"side"},{1,-3.12,-4.46,.57,.042,"short"},
    {1,-3.12,0,1.57,-.11,"second"},{1,2.70,0,1.57,-.03},
    {2,-2.45,0,.117,.232,"ring"},{2,0,0,0,.085,"threshold"},{2,0,-2.25,0,.087,"upper"},
    {2,0,-10,0,.15,"spire"},{2,0,-16,0,.01,"door"},
    {3,0,2.5,-.02,.05,"quiet"},{3,0,0,0,1.51,"well"},
    {3,0,-7,0,-.05,"court"},{3,0,-7,1.57,.05,"outside"},
    {4,0,0,0,.02,"a"}
};
const Path fifth{
    {5,0,0,1.57,.02,"b"},{6,0,0,pi,.02,"c"},{7,0,0,-1.57,-.19,"d"},
    {8,-5,0,1.57,.02,"night"},{8,0,0,1.57,-.04},
    {4,0,0,0,.02,"fifth"}
};
const Path gap{
    {8,0,0,0,-.015,"gap0"},{8,3.317,0,-.085,-.015,"gap62"},
    {8,5.0825,0,-.129,-.015,"gap95"}
};
const Path detour{
    {8,-6.24,0,0,-.13,"left"},{8,-6.24,-12,1.57,-.10},
    {8,-.5,-12,.57,-.17,"perch"},{8,-10.9,-12,-1.57,-.09},
    {8,-10.9,-24,.25,-.18},{8,10.8,-24,1.57,.03}
};
const Path direct{
    {8,10.8,0,0,-.24,"right"},{8,10.8,-9,.04,-.19,"down"},
    {8,10.8,-16,.29,.02},{8,10.8,-24,1.2,.10}
};
const Path crossing{
    {8,14.4,-24,0,.15,"arch"},{8,14.4,-30,0,.12,"under"},
    {8,14.4,-38.45,1.57,.32,"rise"},{8,24.9,-38.45,2.8,.04},
    {8,24.9,-34,-1.57,0,"top"},{8,14.4,-34,0,.08,"entry"},
    {9,20.45,.13,-1.58,.013,"swing19"},{9,19.35,.13,-1.58,.013}
};
const Path overlook{
    {9,10.93,.10,-1.57,-.04},{9,7.05,.1,-1.57,-.04,"turn"},
    {9,7.05,1.75,pi,.29,"flight"},{9,7.05,7.56,pi,.06},
    {9,6.83,8.4,-.13,.055,"return"},{9,1,7.56,-1.57,-.07,"third"},
    {10,-3.2,0,1.57,.02},{10,1.4,0,pi,.01,"port"},
    {10,5.35,0,1.57,-.06,"fourth"},{0,-4.64,48.4,.04,-.11,"back"},
    {0,-4.64,44,.02,-.14,"reveal"},{0,-4.84,38.2,.082,-.105,"natural"}
};

class CircuitWalk : public Route {
    void home() {
        walk(-4.637061,37.8204,.108396,-.1194665);
        check(here()==0 && std::abs(feet().y-game::eclipse::landing)<.002,"return to terrace");
        sample("last");
        if(!folder.empty()) draw("last-fixed",.35f);
        pause(72);
        std::fprintf(stderr,"Circuit complete, %d ticks at 60 Hz, leaf %.6f\n",tick,scene.angle());
    }

public:
    using Route::Route;
    void visit(bool shortcut=false) {
        sampleEvery=2; // offline film at 30 fps, walking remains at 60 Hz
        sample("first",true);
        pause(55);
        follow(ascent);
        if(!shortcut) follow(fifth);
        follow(gap);
        follow(shortcut?direct:detour);
        follow(crossing);
        moveDoor(49);
        const double angle=scene.angle();
        sample("swing47");
        pause(28);
        check(angle>.8 && angle<.9 && scene.angle()==angle,"hold partial angle");
        moveDoor(49);
        walk(17.80,.13,-1.58,.013);
        sample("swing69");
        walk(13.93,-.20,-.31,.17);
        sample("eye");
        pause(44);
        follow(overlook);
        check(scene.angle()==pi*.5,"retain open leaf across turns");
        home();
    }
    void inverse(bool revisit) {
        if(!revisit) scene.reset(world,player);
        follow(overlook,true);
        check(scene.angle()==(revisit?pi*.5:0.),"state upon reverse arrival");
        aim(1.57,.01);
        if(revisit) {
            moveDoor(-100);
            check(scene.angle()==0.,"close from the back");
            sample("closed");
        }
        moveDoor(98);
        check(scene.angle()==pi*.5,"open from behind");
        walk(17.84,.1,1.57,-.02);
        moveDoor(-98);
        check(scene.angle()==0,"close from front");
        follow(crossing,true);
        follow(direct,true);
        follow(gap,true);
        follow(ascent,true);
        home();
    }

    // Deliberately independent of the uninterrupted visit. Move laterally
    // under normal control and freeze just the ink clock for each comparison.
    void survey(const char* prefix) {
        const auto start=feet();
        for(int i=0;i<9;i++) {
            walk(start.x+(i-4)*.5,start.z,.108396,-.1194665);
            draw(std::string(prefix)+std::to_string(i),.35f);
        }
        walk(start.x,start.z,.108396,-.1194665);
    }

    void contacts() {
        scene.reset(world,player);
        seams();
        const auto span=scene.circuit().span;
        player.reset(world,span,{19.514,0,.129});
        moveDoor(105);
        check(scene.angle()==pi*.5,"stationary push stays in reach as leaf recedes");
        moveDoor(-105);
        check(scene.angle()==0.,"pull at the same bearing");
        player.reset(world,span,{17.3,0,.1});
        move({-1,0,0},62);
        check(feet().x>15.57 && feet().x<15.63,"solid leaf below the aperture");
        moveDoor(105);
        move({-1,0,0},39);
        check(feet().x<13.2,"walk through open passage");
        moveDoor(-101);
        check(scene.angle()>.05 && scene.angle()<1.56,"cannot pull through the body");
        const double stopped=scene.angle();
        moveDoor(-60);
        check(scene.angle()==stopped,"no creeping into capsule");
        moveDoor(100);
        check(scene.angle()==pi*.5,"reverse a blocked swing");
        walk(10.89,.1,1.57,.03);
        moveDoor(-107);
        check(scene.angle()==0,"fully shut after stepping back");
        move({1,0,0},90);
        check(feet().x<14.83 && feet().x>14.78,"back face solid");
        moveDoor(100);
        check(scene.angle()<.1,"push towards player stops");
        walk(10.89,.1,1.57,.03);
        moveDoor(100);
        check(scene.angle()==pi*.5,"escape sweep on pull side");
        scene.turnPage(1);
        scene.reset(world,player);
        check(scene.angle()==0 && here()==0 && scene.illustration().plate==render::Plate::Composite,
              "reset state");
        std::fprintf(stderr,"Both faces, obstructed swing, recovery and reset passed\n");
    }
};
} // namespace

int main(int argc,char** argv) {
    CircuitWalk route(argc>1?argv[1]:"",argc>2 && std::string(argv[2])=="--film");
    const bool survey=argc>2 && std::string(argv[2])=="--survey";
    if(survey) route.survey("shut");
    route.visit();
    if(survey) route.survey("open");
    if(argc==1) {
        route.inverse(true);
        route.inverse(false);
        route.visit(true);
        route.contacts();
    }
}
