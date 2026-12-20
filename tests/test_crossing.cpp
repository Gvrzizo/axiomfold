#include "EclipseRoute.h"

namespace {
const Path morning{
    {0,0,-6.1,0,-.08,"walk"},{0,-.55,-16.9,-.40,-.09,"flag"},
    {0,-.34,-22.8,.06,-.068},{0,0,-29.3,0,-.084,"bench"},
    {0,0,-32.5,-.56,-.08},{0,-4.3,-35.4,-1.45,-.06,"turn"},
    {0,-10,-35.4,-2.68,-.04},{0,-10,-32.5,2.78,.031,"upright"},
    {0,-10,-31,2.74,.04,"tower",72},{0,-10,-32.5,-1.73,-.05},
    {0,-15,-32.5,-1.6,-.048,"inside"},
    {1,0,-3.6,pi,.012,"after"},{1,0,0,-2.98,.043,"side",72},
    {1,0,4.45,-2.925,.098,"view"},{1,0,4.3,-.64,-.10,"choice",72},
    {1,0,0,-.55,-.09},{1,-4,0,-1.57,-.06,"again"},
    {2,11,-35.3,pi,-.085},{2,11,-31.3,-2.88,-.08,"inverted",72},
    {2,8,-32.5,-1.61,-.07},{2,2.4,-32.5,-1.95,-.075},
    {2,0,-32.5,pi,-.089,"shade"},{2,.09,-27,3.1,-.08,"below"},
    {2,.1,-21.15,2.35,.15,"tail",72},{2,.1,-15,2.95,.02},
    {2,.1,-11.5,-2.48,.1,"sky"},{2,.1,-7.8,-1.8,.14,"city"},
    {2,0,-3.9,pi,-.05,"door"},{3,2.8,5.55,-.53,-.088,"water",72}
};
const Path optional{
    {3,4.5,5.5,1.54,-.12},{3,4.5,1.9,.2,-.07},{3,8,0,1.27,-.09},
    {3,11.9,0,1.57,-.02,"outer"},{4,0,0,1.57,0,"a"},{5,0,0,pi,0,"b"},
    {6,0,0,-1.57,-.11,"c"},{7,0,0,-.36,-.12,"d"},{8,0,0,0,-.12},
    {8,-.56,-.92,-.04,-.25,"fifth"},{8,0,0,1.56,-.09},{4,0,0,-1.57,-.09},
    {3,11.9,0,-1.57,-.06},{3,8,0,-1.57,-.09},{3,4.5,1.9,-2.23,-.06},
    {3,4.5,5.5,-2.8,-.09},{3,2.8,5.55,-.58,-.09}
};
const Path evening{
    {3,-2.3,5.54,-.6,-.17,"court"},{3,-5.8,5.54,-.23,-.082},
    {3,-5.8,-3.5,0,-.086,"rim"},{3,-5.8,-7.8,-1.31,-.22,"brass",72},
    {3,-5.8,-10.7,-.1,-.23,"night"},{3,-5.8,-14.9,pi,.09,"behind"},
    {3,-5.8,-18,1.46,-.075,"approach"},
    {9,-3.42,.48,.21,-.08,"window"},{9,-.4,.01,.086,-.066,"line",72}
};
const Path wrong{
    {9,-6.2,0,-.47,-.07},{9,-6.25,-8.2,0,-.06,"left"},
    {9,-6.25,-12,1.34,-.12},{9,-1.54,-12,1.26,-.16,"stop"},
    {9,-1.54,-12,.43,-.21,"across",72},{9,-6.25,-12,-1.64,-.14},
    {9,-6.25,-8.4,pi,-.1},{9,-6.25,0,2.47,-.08},
    {9,-.4,.01,.086,-.066}
};
const Path descent{
    {9,3.05,0,-.06,-.111,"gap"},{9,5.1,0,-.13,-.2,"apart",72},
    {9,9.5,0,.26,-.26,"right"},{9,9.5,-5.6,0,-.35,"ramp"},
    {9,9.5,-17,-.06,-.04,"vault"},{9,9.5,-26,0,.16,"under"},
    {9,9.5,-39,-1.57,.05,"bend"},{9,5.6,-39,-2.65,.62,"upward"},
    {9,-1,-39,-2.11,.23,"stair-side"},{9,-8.1,-39,-1.9,.17},
    {9,-13.75,-39,-2.94,.21},{9,-13.75,-34,1.57,.46,"stairs"},
    {9,-3.58,-34,1.57,.08},{10,0,.85,.03,.06,"slit",72},
    {10,0,0,1.45,.03},{10,3.8,0,1.57,.072,"front",72},
    {11,12.52,0,1.57,.06,"hole"},{11,14.20,0,1.57,.025}
};
const Path finish{
    {11,17.43,.38,1.49,-.02,"past"},{11,17.49,.65,-.145,-.024,"reverse",72},
    {11,17.64,1.75,-.17,-.01,"recess",72},{11,20.3,0,1.51,-.05},
    {11,27.85,0,1.57,.062,"destination"},{12,-2.1,0,1.57,-.08},
    {12,0,0,2.98,-.07,"last-bend"},{9,.70,10.97,.015,-.057,"paper"},
    {9,.94,9.44,.064,-.057,"print",72},{9,.98,5,.084,-.091,"steps"},
    {9,-.4,.01,.086,-.066,"mark",72}
};
const Path shortcut{
    {9,1,9.2,pi,-.04},{9,5.1,10.15,2.85,-.08},
    {3,8,4.7,.04,-.07},{3,8,0,-1.47,-.06},{3,4.5,1.9,-2,-.14},
    {3,4.5,5.5,pi,-.09},{3,2.8,5.55,-1.46,-.1}
};

class BridgeWalk : public Route {
public:
    BridgeWalk(std::string out,bool movie,bool preview):Route(out,movie,true) {
        sampleEvery=preview ? 24 : 2;
    }
    void visit(bool tour,bool detour) {
        sample("first",true);
        pause(48);
        follow(morning);
        if(tour) follow(optional);
        follow(evening);
        sample("before",true);
        if(detour) follow(wrong);
        follow(descent);
        platform::InputState key;
        key.moveY=1;
        for(int i=0;i<39;i++) advance(key);
        const double partial=scene.angle();
        sample("push");
        pause(30);
        check(partial>.1 && partial<1.3 && scene.angle()==partial,"push, release and pause");
        key.moveY=-.61f;
        for(int i=0;i<10;i++) advance(key);
        check(scene.angle()==partial,"stepping back does no work");
        // Keep walking into the moving face as it turns to the left.
        // No grab, mouse button, or angle override.
        key.moveX=-.72f;
        key.moveY=.59f;
        for(int i=0;i<56;i++) advance(key);
        check(scene.angle()==pi*.5,"body pressure alone reaches the buffer");
        sample("open");
        follow(finish);
        check(scene.angle()==pi*.5,"angle retained through return");
        pause(52);
        std::fprintf(stderr,"Full walk %d steps\n",tick);
    }
    void backwards() {
        follow(shortcut);
        follow(optional,true);
        follow(shortcut,true);
        follow(finish,true);
        check(scene.angle()==pi*.5,"state persists after the court");
        walk(13.9,.1,-1.57,-.03);
        moveDoor(-108);
        check(scene.angle()==0,"closed from approach");
        follow(descent,true);
        follow(evening,true);
        follow(morning,true);
        walk(0,.15,0,-.08);
        std::fprintf(stderr,"Reverse complete\n");
    }
    void tests() {
        scene.reset(world,player);
        seams();
        const auto& charts=scene.illustration().charts;
        for(auto ids : {std::array<int,3>{0,1,2},{9,10,11},{11,12,9}}) {
            auto axis=[&](int k){return charts[ids[k]].toCity.col(1).xyz();};
            check(std::abs(axis(0).dot(axis(1)))<1.e-6 && (axis(0)+axis(2)).length()<1.e-6,
                  "two right angles invert the exterior up axis");
        }
        scene.reset(world,player);
        const auto span=scene.crossing().span;
        player.reset(world,span,{16,0,.1});
        move({-1,0,0},43);
        check(feet().x>15.57 && feet().x<15.63,"solid back face");
        moveDoor(101);
        check(scene.angle()<.1,"no crush");
        move({1,0,0},55);
        moveDoor(103);
        check(scene.angle()==pi*.5,"open from the rear");
        walk(17.4,.12,0,0);
        moveDoor(-120);
        const double jammed=scene.angle();
        moveDoor(-22);
        check(jammed>.05 && jammed<1.54 && jammed==scene.angle(),"no creeping");
        moveDoor(100);
        walk(19.6,.1,-1.57,.03);
        moveDoor(-107);
        check(scene.angle()==0,"free on withdrawal");
        scene.turnPage(1);
        scene.reset(world,player);
        check(scene.angle()==0 && here()==0 && scene.illustration().plate==render::Plate::Composite,
              "restore on reset");
        std::fprintf(stderr,"Door tests passed\n");
    }
};
} // namespace

int main(int argc,char** argv) {
    const std::string mode=argc>2 ? argv[2] : "";
    const bool preview=mode=="--preview";
    const bool movie=mode=="--film" || preview;
    BridgeWalk route(argc>1 ? argv[1] : "",movie,preview);
    route.visit(mode!="--film",true);
    if(argc==1) {
        route.backwards();
        route.tests();
        route.visit(false,false);
    }
}
