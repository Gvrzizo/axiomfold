#include "tests/MeridianWalk.h"

namespace {
using namespace axiom;

struct Journey : test::MeridianWalk {
    using MeridianWalk::MeridianWalk;

    void arrive() {
        photo("00-headland");
        input(300, 0, 1);
        check(cell() == 0 && feet().z < 15 && std::abs(feet().y) < .01, "approach by holding W");
        look({-20, 1, 10});
        photo("01-fork");
    }

    void feed() {
        go(-20, 14.2);
        look({-20, .555, 11.7});
        photo("02-brass");
        take(beam().id);
        photo("03-held");
        input(40, 0, 0, 1);
        photo("04-push");
        input(78, 0, 0, 1);
        check(held() == beam().id && beam().pose.cell == scene.rooms().e, "pushed broadside through feed");
        release();
        check(std::abs(beamPos().z - 2.65) < .50 && beam().pose.uniformScale == 1 && !split(),
              "entire beam rests in fifth room at the original scale");
        look({-20, .3, 7.2});
        photo("05-stored");
    }

    void doorway() {
        walk(-12.5, 13.3);
        look({-11.4,1.83,7}); photo("06-portico");
        look({-5, 1.30, 10});
        photo("06-south");
        walk(-12.5, 7);
        look({0, 1.56, 7});
        photo("07-entrance");
        go(-9, 7, scene.rooms().a);
        go(-3.6, 2);
        look({0, 1, 1.5});
        photo("08-armillary");
        walk(0, 0);
    }

    void toPress() {
        auto r = scene.rooms();
        walk(0, -6, r.b); go(0, 0);
        look({-4, 1.3, 0}); photo("09-pipes");
        walk(6, 0, r.c); go(0, 0);
        look({0, 1.2, -4}); photo("10-hourglass");
        walk(0, 6, r.d); go(0, 0);
        look({4, 1.2, 0}); photo("11-helix");
        walk(-6, 0, r.e); go(2.4, 0);
        look({-2.35, .54, 2.65}); photo("12-fifth");
        check(cell() == beam().pose.cell && size() == 1, "the sorting floor is part of the circuit");
        go(-1, -.55);
        look({-2.5, .55, 4.8}); photo("13-feed-back");
        go(-2.9, -1.45);
        look({-7, 1.44, -1.45}); photo("14-high-door");
        go(-6, -1.45, 0); go(-21.6, .25);
        look({-17, 5.2, 2.38}); photo("15-both");
        go(-17.24, -.74);
        const auto &ordinary = world.portals[scene.harbour().terrace];
        look((ordinary.dstToSrcMatrix * beam().pose.frame).col(3).xyz());
        const auto ray = spatial::GeodesicRay::cast(world, 0, player.eyePositionInCell(), player.eyeForwardInCell());
        check(ray.entityId == beam().id && ray.portalHops == 1 && ray.portalPath[0] == ordinary.id,
              "ordinary view of the workpiece");
        photo("15-normal");
        look({-29, 4.27, 5.5}); photo("16-quay");
        go(-19.4, .2);
        walk(-19.4, 5.5);
        go(-18.5, 5.5);
        check(size() == 1 && std::abs(feet().y - 4) < .01, "unit door comes out on upper quay");
    }

    void drawOut() {
        const auto &gate = world.portals[scene.harbour().press];
        const auto end = (gate.dstToSrcMatrix * beam().pose.frame * Vec4d{-1.30,0,0,1}).xyz();
        look(end);
        const auto ray = spatial::GeodesicRay::cast(world, 0, player.eyePositionInCell(), player.eyeForwardInCell());
        check(ray.entityId == beam().id && ray.portalHops == 1 && ray.portalPath[0] == gate.id,
              "same beam through magnifying window");
        photo("17-end");
        take(beam().id);
        check(beam().pose.cell == scene.rooms().e && beam().pose.uniformScale == 1 && !split(),
              "picking the image does not process the object");
        photo("18-unscaled-grip");
        input(37, 0, -1);
        photo("19-rim");
        check(split() && beam().pose.cell == scene.rooms().e && beam().pose.uniformScale == 1,
              "projected leading end while centre remains in E");
        input(21, 0, -1, -1);
        photo("20-centre");
        check(split() && beam().pose.cell == 0 && beam().pose.uniformScale == 2,
              "centre crosses the scale plane once");
        input(25, 0, -1, -1);
        check(!split() && held() == beam().id, "fully withdrawn");
        photo("21-large");
        release(45);
        check(beam().pose.cell == 0 && beam().pose.uniformScale == 2 &&
              std::abs(beamPos().y - 4.09) < .003, "enlarged beam rests on quay");
        look(beamPos());
        photo("22-parked");
    }

    void bridge() {
        go(-25.97, 4.16);
        go(-18.20, 4.16);
        go(-18.20, 5.5);
        look(beamPos() + Vec3d{2.60,.04,0});
        photo("23-around");
        take(beam().id);
        go(-25.48, 5.5);
        photo("24-push");
        release();
        check(std::abs(beamPos().x + 29) < .31 && std::abs(beamPos().y - 4.09) < .003 &&
              std::abs(beamPos().z - 5.5) < .55 && !split(), "overlaps both banks");
        look({-29, 4.1, 5.50}); photo("25-span");
        go(-29, 5.5);
        check(player.capsule().grounded && feet().y > 4.15, "full body walking on the beam");
        photo("26-full");
        look({-34, 4.6, 5.5}); input(52, 0, 1);
        check(std::abs(feet().x + 31.68) < .06, "head stopped by gate");
        photo("27-impasse");
        walk(-24, 5.5);
    }

    void small() {
        const auto r = scene.rooms();
        look({-17, 5.05, 5.5}); photo("28-low-window");
        go(-16, 5.5, r.e);
        go(-3.10, 2.65);
        check(size() == .5 && beam().pose.uniformScale == 2, "opposite paths accumulate independently");
        look({-5, .8, -1.45}); photo("29-small");
        go(-3.10, -1.45);
        walk(-6, -1.45, 0); go(-20.5, .25);
        look({-17, 5.1, 3.25}); photo("30-contrast");
        check(size() == .5 && std::abs(feet().y - 4) < .001, "ordinary return keeps half scale");
        go(-21.6, 5.5);
        look({-32, 4.3, 5.5}); photo("31-small-span");
        go(-29, 5.5);
        check(player.capsule().grounded && feet().y > 4.15, "half body supported over water");
        photo("32-on-bridge");
        go(-32.9, 5.50); photo("33-arch");
        go(-35.5, 5.5);
        check(size() == .5 && feet().y > 3.99, "through the gate");
        look({-41,4.78,5.5}); photo("34-exit");
        look({-39,4.84,7.4}); photo("34-glass");
    }

    void shortBeam() {
        // Test the tempting first attempt. Move the same beam out through
        // the walk-through arch, try it, then bring it back and change route.
        const auto store = scene.rooms().e;
        walk(6,0,store);
        go(0,2.65);
        look(beamPos() + Vec3d{1.22,.045,0});
        take(beam().id);
        const auto original = beamPos();
        input(20,0,0,0,false,1);
        check(held() == beam().id && std::abs(beam().pose.frame(2,0)) > .4, "turn about the grip");
        photo("120-turn");
        input(20,0,0,0,false,-1);
        check((original-beamPos()).length() < .002, "reverse turn preserves the grip");
        go(0,-1.45);
        go(-6,-1.45,0);
        go(-21.5,.25);
        check(held()==beam().id && !split() && beam().pose.cell == 0 &&
              size() == 1 && beam().pose.uniformScale == 1, "carry both through the normal door");
        photo("121-ordinary");
        go(-21.5,3.48);
        check(held() == beam().id && beam().feedback == InteractionFeedback::Blocked &&
              beamPos().z < 3.1, "far end stops at the corner before the visitor does");
        photo("121-corner");
        go(-19.4,3.48);
        go(-19.4,5.90);
        go(-24.35,5.90);
        release();
        check(std::abs(beamPos().x+26.70) < .02 && std::abs(beamPos().y-4.045) < .002,
              "short cantilever stands on the near bank");
        look({-29,4,5.5});
        photo("122-short");
        go(-27.68,5.5);
        check(player.capsule().grounded && feet().y > 4.08, "the short beam works as a step");
        photo("123-step");
        input(20,0,1,0,true);
        double low = feet().y;
        for (int i = 0; i < 120; ++i) {
            input(1);
            low = std::min(low, feet().y);
        }
        check(low < 0 && feet().x > -27 && size()==1, "jump from the short beam falls short");
        photo("124-stranded");
        go(-24.35,5.5);
        look(beamPos() + Vec3d{1.22,.045,0});
        take(beam().id);
        go(-19.15,5.5);
        release();
        go(-19.15,6.85);
        go(-23.3,6.85);
        go(-23.3,5.5);
        look(beamPos() - Vec3d{1.22,-.045,0});
        take(beam().id);
        go(-23.3,.25);
        go(-16,.25,store);
        go(-4.15,-1.45);
        go(-4.15,2.65);
        release();
        check(beam().pose.cell == store && !split() && (original-beamPos()).length() < .2,
              "back at the workshop without undo or reset");
        photo("125-retry");
        go(-4.15,-1.45);
        walk(-6,-1.45,0);
        go(-19.4,.2);
        walk(-19.4,5.5);
        go(-18.5,5.5);
        drawOut();
        bridge();
        small();
    }

    void inverse() {
        // Side-carry out to the near lip and deliberately leave the far end
        // short. Only one end is supported, so the sea recovery must work.
        const auto quay = beamPos();
        go(-25.97, 6.85);
        go(-19.37, 6.85);
        look({-19.37,4.17,5.5});
        take(beam().id);
        go(-25.82, 6.85);
        photo("50-one-bank");
        release(72);
        check((quay - beamPos()).length() < .02 && beam().pose.uniformScale == 2,
              "unstable overhang recovered to dry land at 2x");
        photo("51-recovered");
        go(-19.37, 6.85);
        look({-19.37,4.17,5.5});
        take(beam().id);
        go(-26.65, 6.85);
        release();
        check(std::abs(beamPos().x + 29) < .1, "side carry is a second way to bridge");
        look({-28, 4.12, 5.5}); photo("52-side-span");
        look({-26.65,4.17,5.5});
        take(beam().id);
        go(-19.37, 6.85);
        release();
        check((quay - beamPos()).length() < .03, "take back the beam without changing size");
        go(-26.22, 6.85);
        go(-26.22, 5.50);
        look(beamPos() - Vec3d{2.60,0,0});
        take(beam().id);
        go(-20.9, 5.50);
        check(split() && beam().pose.cell == scene.rooms().e, "reverse centre crossing");
        photo("53-reverse");
        go(-18.5, 5.5);
        level = true;
        input(38,0,0,1);
        release(45);
        check(beam().pose.uniformScale == 1 && !split() && std::abs(beamPos().x + 2.35) < .32,
              "beam physically returned via press");
        photo("54-normal");
        walk(-19.15, .25);
        walk(-15.5, .25, scene.rooms().e);
        go(-2.90, -1.45);
        look(beamPos()); photo("55-stored-again");
        walk(0, 0); walk(0, -6, scene.rooms().a);
        go(0, 0); walk(-3.7, 2); walk(-6, 2, 0);
        go(-12.4, 7); walk(-12.4, 13.7); walk(-20,13.7);
        look({-20, .085, 7.15});
        take(beam().id); photo("56-regrip");
        look({-20, .95, 7.15});
        input(10);
        level = true;
        input(39, 0,0,-1);
        photo("57-sill");
        input(37, 0,0,-1);
        release(52);
        look(beamPos()); photo("58-return");
        check(!split() && beam().pose.cell == 0 && beam().pose.uniformScale == 1 &&
              std::abs(beamPos().y - .511) < .002 && std::abs(beamPos().z - 11.7) < .30,
              "same beam back on the original trestle");
    }

    void hardStop() {
        go(-25.97,4.16);
        go(-18.20,4.16);
        go(-18.20,5.5);
        look(beamPos()+Vec3d{2.60,.04,0});
        const auto quay = beamPos();
        take(beam().id);
        input(66,0,1);
        release(180);
        check(!beam().visible && !split() && scene.carry().hoveredEntity() == INVALID_ID,
              "a blocked refuge cannot leave a false bridge hanging over water");
        photo("47-lost");
        input(7,0,1);
        check(beam().visible && (beamPos()-quay).length()<.001 &&
              beam().feedback == InteractionFeedback::Lost, "restore when last support is clear");
        look(beamPos());
        photo("47-behind");
        undo();
        take(beam().id);
        input(91,0,1);
        check(held()==beam().id && beamPos().x < -29.3 && beamPos().x > -29.46,
              "far jamb stops a prolonged shove");
        photo("47-butted");
        release(50);
        input(25,0,1);
        check(player.capsule().grounded && feet().x < -28 && feet().y > 4.15 &&
              beamPos().x < -29.30, "the near end still bears on stone");
        photo("48-late-release");
    }

    void follow() {
        // Reach for the middle from inside E. First the beam and then
        // the still-gripping visitor crosses L on a single forward push.
        const auto r = scene.rooms();
        walk(-16,5.5,r.e);
        go(-4.25,2.65);
        walk(-4.25,.8);
        walk(1.9,.8);
        walk(1.9,2.65);
        look(beamPos()+Vec3d{0,.04,0});
        take(beam().id);
        photo("102-from-store");
        int outside = 0;
        for (int k = 0; k < 211 && outside < 24; ++k) {
            const auto last = beamPos();
            const auto oldCell = beam().pose.cell;
            input(1,0,1);
            check(held() == beam().id, "continuous grip");
            if (oldCell == 0)
                check(std::abs(beamPos().x - last.x + .09) < .0002 && std::abs(beamPos().y - 4.09) < .0002,
                      "no recoil as the visitor grows back to normal");
            if (cell()==0) {
                if (outside++ == 0) photo("104-follow");
            } else if (oldCell != 0 && beam().pose.cell == 0) {
                check(size() == .5 && beam().pose.uniformScale == 2 && split(), "beam first");
                photo("103-first");
            }
        }
        check(outside == 24 && size() == 1 && !split(), "visitor follows");
        input(16,0,1);
        release();
        photo("105-pushed");
        check(beam().pose.cell == 0 && beamPos().x < -28.7, "place directly from inside the store");
        go(-29,5.5);
        check(player.capsule().grounded && feet().y > 4.15, "cross with the beam pushed from behind");
        photo("106-walk");
    }

    void detours() {
        const auto r = scene.rooms();
        go(-20, 13.20);
        look({-20, .556, 11.7});
        take(beam().id);
        level = true;
        input(110, 0, 0, 1);
        release(50);
        check(beam().pose.cell == r.e && beamPos().z < 1.85, "overshoot misses the magnifying window");
        photo("90-too-far");
        look({-20,.09,6.35});
        take(beam().id);
        level = true;
        input(18, 0, 0, -1);
        release();
        check(std::abs(beamPos().z - 2.65) < .06, "withdraw through the same opening to correct");
        photo("91-correct");
        doorway();
        walk(6,0,r.e);
        go(0,-1.45);
        look(beamPos());
        check(size() == 1 && !split(), "reverse from A straight to the fifth room");
        photo("92-shortcut");
        walk(-6,-1.45,0);
        go(-21,.25);
        walk(-21,5.5);
        walk(-26.82,5.5);
        look({-33,4.8,5.5});
        photo("93-empty");
        input(23,0,1,0,true);
        photo("94-jump");
        double low = feet().y;
        for (int i = 0; i < 120; ++i) {
            input(1);
            low = std::min(low,feet().y);
        }
        check(low < 0 && feet().x > -27 && std::abs(feet().y - 4) < .001,
              "a bare jump under the vault returns to the near bank");
        photo("95-rescue");

        // Shrink first. The same two-metres-tall opening which admits this
        // visitor at full size has a very different apparent depth on return.
        go(-22,5.5);
        walk(-16,5.5,r.e);
        go(-4.30,2.65);
        check(size() == .5 && beam().pose.uniformScale == 1, "smaller visitor, stored beam unchanged");
        look(beamPos());
        photo("96-before");
        go(-4.30,-1.45);
        walk(-6,-1.45,0);
        go(-19.3,.25);
        walk(-19.3,5.5);
        go(-18.5,5.5);
        const auto &press = world.portals[scene.harbour().press];
        look((press.dstToSrcMatrix * beam().pose.frame * Vec4d{-1.30,0,0,1}).xyz());
        take(beam().id);
        input(75,0,-1);
        release(42);
        check(split() && beam().pose.cell == r.e, "leave just the white end of the beam on the quay");
        const Vec3d saved = beamPos();
        const auto fragment = scene.carry().fragment(beam().id);
        const auto nearEnd = world.entities[fragment].pose.frame * Vec4d{-2.60,0,0,1};
        look(nearEnd.xyz());
        photo("97-interrupted");
        take(beam().id);
        input(58,0,-1,-1);
        check(beam().pose.uniformScale == 2 && beam().pose.cell == 0, "resume by grabbing the clipped end");
        undo();
        check(split() && beam().pose.cell == r.e && (beamPos() - saved).length() < .0001 &&
              (world.entities[fragment].pose.frame * Vec4d{-2.60,0,0,1} - nearEnd).xyz().length() < .0001,
              "undo restores both parts of one object");
        photo("98-rewind");
        take(beam().id);
        input(90,0,-1,-1);
        check(held() == beam().id && !split() && size() == .5 && beam().pose.uniformScale == 2,
              "draw out a full length beam while small");
        release();
        look(beamPos());
        photo("99-together");
        go(-25.92,6.85);
        go(-19.4,6.85);
        look({-19.4,4.17,5.5});
        take(beam().id);
        go(-26.68,6.85);
        release();
        check(std::abs(beamPos().x + 29) < .12, "small visitor drags the large beam across the banks");
        go(-26.68,5.5);
        walk(-29,5.5);
        check(player.capsule().grounded && feet().y > 4.15, "on the alternate bridge");
        photo("100-across");
        go(-35.5,5.5);
        check(size() == .5 && feet().y > 3.99, "opposite order reaches the glass courtyard");
        look({-39,4.84,7.4});
        photo("101-court");
    }

    void sealLoop() {
        // Try the workshop with the small seal. Change only its path, then
        // compare it with the original pedestal from the same spot.
        const auto hall = scene.rooms().e;
        const auto &seal = world.entities[scene.harbour().seal];
        const auto pos = [&] { return seal.pose.frame.col(3).xyz(); };
        const auto original = pos();
        auto compare = [&](const char *name) {
            std::printf("seal#%u  cell %u (%.3f %.3f %.3f)x%g\n", seal.id, seal.pose.cell,
                        pos().x, pos().y, pos().z, seal.pose.uniformScale);
            photo(name);
        };
        walk(-12,14.2);
        walk(-5,14.2);
        look(original);
        compare("130-miniature");
        take(seal.id);
        look({-5,1.10,12.15});
        input(6);
        level = true;
        go(-20,14.2);
        input(83,0,0,1);
        compare("131-upstage");
        release(50);
        check(seal.pose.cell == hall && std::abs(pos().z-2.65) < .24, "seal through street window");
        doorway();
        walk(6,0,hall);
        go(0,-1.45);
        walk(-6,-1.45,0);
        go(-19.40,.25);
        walk(-19.40,5.5);
        go(-18.5,5.5);
        const auto &gate = world.portals[scene.harbour().press];
        look((gate.dstToSrcMatrix * seal.pose.frame).col(3).xyz());
        take(seal.id);
        check(seal.pose.uniformScale == 1, "hold the small seal through the large opening");
        compare("132-through-window");
        input(70,0,-1,-1);
        release(35);
        check(seal.pose.cell==0 && seal.pose.uniformScale==2 && size()==1, "double the seal alone");
        look(pos());
        compare("133-quay");
        take(seal.id);
        look({pos().x,5.0,pos().z});
        input(12);
        level = true;
        go(-23.40,feet().z);
        go(-23.40,feet().z+.25-pos().z);
        go(-16,.25,hall);
        go(-4.20,-1.45);
        release(45);
        look(pos());
        compare("134-double");
        check(seal.pose.cell==hall && seal.pose.uniformScale==2 && size()==1, "ordinary arch preserves size");
        go(pos().x,-3.30);
        look(pos());
        take(seal.id);
        look({pos().x,1.09,pos().z});
        input(8);
        level = true;
        go(-2.35,0);
        go(-2.35,4.11);
        compare("135-out");
        release(45);
        check(seal.pose.cell == 0 && seal.pose.uniformScale==2 && pos().z>10,
              "take the enlarged seal out through the original window");
        walk(0,0);
        walk(0,-6,scene.rooms().a);
        go(0,0);
        walk(-3.7,2);
        walk(-6,2,0);
        go(-12.4,7);
        walk(-12.4,14.2);
        walk(-20,14.2);
        look(pos());
        compare("136-front");
        take(seal.id);
        look({-20,1.52,pos().z});
        input(15);
        level = true;
        input(26,0,0,-1);
        go(-5,feet().z+12.15-pos().z);
        release(60);
        go(-5,14.2);
        look(original);
        compare("137-keepsake");
        check(size()==1 && seal.pose.uniformScale==2 && held()==INVALID_ID &&
              (pos()-Vec3d{-5,1.04,12.15}).length() < .10 &&
              (beamPos()-Vec3d{-20,.511,11.70}).length() < .002 && beam().pose.uniformScale==1,
              "only the seal grew, back on the original pedestal");
    }

    void stack() {
        const auto &seal = world.entities[scene.harbour().seal];
        go(-20,14.2);
        look({-20,.555,11.7});
        take(beam().id);
        look({-20,1.45,11.7});
        input(12);
        level = true;
        go(-5,14.2+12.15-beamPos().z);
        release(60);
        check(beam().visible && std::abs(beamPos().y-1.085) < .001, "beam on movable seal");
        look(seal.pose.frame.col(3).xyz());
        photo("107-stack");
        take(seal.id);
        level = true;
        go(-8,feet().z);
        release(100);
        check(beam().visible && std::abs(beamPos().y-.625) < .001 && std::abs(beamPos().x+5) < .01,
              "removing the support lets the top item land on stone");
        look(beamPos());
        photo("108-settled");
        undo();
        check(beam().visible && std::abs(beamPos().y-1.085)<.001, "stack restored");
        take(seal.id);
        level = true;
        go(-5.4,feet().z);
        release(100);
        check(beam().visible && std::abs(beamPos().x+20)<.001, "an unstable stack cannot erase its own refuge");
        look(beamPos());
        photo("109-retrieved");
    }

    void gutter() {
        // A physical shortcut discovered while testing the wall footing.
        // No beam, no direct pose edits and no test-specific portal.
        doorway();
        const auto r = scene.rooms();
        walk(6,0,r.e);
        go(0,-1.45);
        walk(-6,-1.45,0);
        go(-19.3,.25);
        for (int i = 0; i < 3; ++i) {
            walk(-19.3,5.5);
            walk(-16,5.5,r.e);
            go(-3.8,2.65);
            walk(-3.8,-1.45);
            walk(-6,-1.45,0);
            go(-19.3,.25);
        }
        check(size() == .125, "three small circuits");
        walk(-23.4,3.7);
        look({-33,4.1,3.7});
        photo("110-footing");
        input(500,0,1);
        check(feet().y > 3.98 && feet().x < -28 && player.capsule().grounded, "riding the narrow coping");
        photo("111-on-edge");
        input(225,0,1);
        input(20);
        check(feet().x < -31 && std::abs(feet().y-4)<.001, "across without touching cargo");
        walk(-31.47,5.5);
        walk(-36,5.5);
        photo("112-through");
        walk(-37.11,6);
        walk(-37.11,10.75);
        walk(-35.22,10.75);
        walk(-35.22,20);
        walk(-25.2,20);
        walk(-22.86,17.39);
        walk(-22.86,18.21);
        walk(-22.55,18.21);
        look({-18.95,9.475,20.51});
        photo("113-gutter");
        go(-18.95,20.51);
        walk(-17.4,19.55);
        check(std::abs(feet().y-9.28)<.001, "the brass gutter reaches the lookout");
        look({-15.5,9.4,18.2});
        for (int i = 0; i < 210; ++i) input(1,0,1,0,i%50 == 0);
        input(80);
        look({-3.6, 3.75, 2.8}); photo("114-roofs");
        look({-11,9.4,18.2});
        input(340,0,1);
        input(200);
        check(std::abs(feet().y)<.001 && size()==.125 && beam().pose.uniformScale==1 &&
              (beamPos()-Vec3d{-20,.511,11.7}).length()<.001, "back on the lower road, beam untouched");
        photo("115-home");
    }

    void windows() {
        // One seal, carried around the actual building. Set it down on
        // each inner floor, then look over the sill and retrieve it.
        const auto r = scene.rooms();
        const auto id = scene.harbour().seal;
        const auto &seal = world.entities[id];
        const auto pos = [&]{ return seal.pose.frame.col(3).xyz(); };
        auto at = [&](Vec3d p){ go(p.x,p.z); };
        const auto ticks = [](double distance){ return int(std::lround(distance / (3.5 * dt))); };
        walk(-12,14.2);
        walk(-5,14.2);
        look(pos());
        take(id);
        look({-5,1.56,9});
        input(12,0,0,-1);
        struct Window {
            Vec3d base, outward;
            CellId room;
            std::string name;
        };
        const Window tour[] = {
            {{-5,0,10}, {0,0,1}, r.a, "A"},
            {{10,0,5}, {1,0,0}, r.d, "D"},
            {{5,0,-10}, {0,0,-1}, r.c, "C"},
            {{-10,0,-5}, {-1,0,0}, r.b, "B"},
        };
        Vec3d previous{};
        for (const auto &[base,dir,room,name] : tour) {
            if (previous.lengthSq()) {
                at((previous + dir) * 13.85);
                at(base + dir * 3.85);
            }
            at(base + dir * 3.15);
            look(base + Vec3d{0,1.27,0});
            check(held()==id && seal.pose.cell==0, "carry along exterior");
            level = true;
            input(ticks((pos()-base).dot(dir) + 2.20),0,0,1);
            photo((name+"-in").c_str());
            check(held()==id && seal.pose.cell==room, "entered corresponding room");
            release(55);
            const auto centre = base - dir * 5;
            look(centre + pos());
            input(1);
            photo((name+"-down").c_str());
            check(seal.pose.cell==room && std::abs(pos().y-.23)<.001 &&
                  scene.carry().hoveredEntity()==id, "retrievable beyond the sill");
            take(id);
            look(base + Vec3d{0,1.56,0});
            input(8);
            level = true;
            input(ticks((feet()-centre-pos()).dot(dir) - 1.38),0,0,-1);
            level = false;
            input(1);
            photo((name+"-out").c_str());
            check(held()==id && seal.pose.cell==0 && seal.pose.uniformScale==1 &&
                  !world.entities[scene.carry().fragment(id)].visible, "withdraw the whole seal");
            at(base + dir * 3.85);
            previous = dir;
        }
        release(60);
        check(seal.visible && seal.pose.cell==0 && std::abs(pos().y-.23)<.001, "land on west walk");
    }

    void circuit() {
        const auto r = scene.rooms();
        const auto id = scene.harbour().seal;
        const auto &seal = world.entities[id];
        auto marker = [&]{ return seal.pose.frame.col(3).xyz(); };
        walk(-12, 14.2);
        walk(-5, 14.2);
        look({-5, 1.36, 10});
        photo("60-A");
        look(marker());
        input(1);
        check(scene.carry().hoveredEntity() == id, "seal is highlighted");
        // A flick and a press can arrive in one SDL poll.
        platform::InputState press;
        press.mouseYawDelta = .33f;
        press.grabPressed = holding = true;
        step(press);
        check(held() == id, "grab before turn");
        release();
        undo();
        check((marker() - Vec3d{-5,.81,12.15}).length() < .001, "restore actual state on undo");
        photo("61-seal");
        take(id);
        look({-5,1.45,9});
        level = true;
        input(61,0,0,1);
        photo("62-deposit");
        release(40);
        check(seal.pose.cell == r.a && seal.pose.uniformScale == 1 && marker().y > .22, "seal inside A");
        const auto left = marker();
        look({-5, .68, 8.50});
        photo("63-from-south");
        walk(12.95, 14.20);
        look({7,2,7}); photo("64-SE");
        walk(12.95, 5);
        look({10,1.27,5}); photo("65-D");
        walk(12.95, -12.95);
        look({7,2,-7}); photo("66-NE");
        walk(5,-12.95);
        look({5,1.27,-10}); photo("67-C");
        walk(-12.95, -12.95);
        look({-7,2,-7}); photo("68-NW");
        walk(-12.95,-5);
        look({-10,1.27,-5}); photo("69-B");
        walk(-12.95,12.95);
        look({-7,2,7}); photo("70-SW");
        walk(-5, 14.20);
        check(seal.pose.cell == r.a && (marker() - left).length() < .001, "unchanged through an exterior lap");
        look({-5, .68, 8.50}); photo("71-A-again");
        doorway();
        look(left); photo("72-from-inside");
        const auto ray = spatial::GeodesicRay::cast(world,r.a,player.eyePositionInCell(),player.eyeForwardInCell());
        check(ray.entityId == id && ray.portalHops == 0, "saw the seal from inside the room");
        take(id);
        look({0, 1.56, 4.9});
        const int pull = int(std::round(((marker()-player.eyePositionInCell()).length()-1.42)/(3.5*dt)));
        check(pull>0 && pull<65, "room to carry the seal");
        input(pull,0,0,-1);
        const auto face = seal.pose.frame.col(2).xyz();
        photo("72-a-sign");
        // No rotation button. Even facing exactly the same direction in
        // A, a different face of the very same object comes back.
        struct Leg { double x, z; CellId dest; };
        for (Leg leg : {Leg{0,-6,r.b}, Leg{6,0,r.c}, Leg{0,6,r.d}, Leg{-6,0,r.e}, Leg{0,-6,r.a}}) {
            walk(leg.x,leg.z,leg.dest);
            go(0,0);
            check(held()==id && seal.pose.cell==cell() && seal.pose.uniformScale==1, "continuous hold around loop");
        }
        look({0,1.56,4.9});
        check(cell()==r.a && std::abs(face.dot(seal.pose.frame.col(2).xyz())) < .0001,
              "a quarter turn of the seal at the same viewing angle");
        photo("72-b-sign");
        look({0, 1.5, 4.9});
        level = true;
        input(41+pull,0,0,1);
        photo("73-return-window");
        release(50);
        check(seal.pose.cell == 0 && seal.pose.uniformScale == 1, "placed back outside from inside");
        look({0, 1.2, 6.7}); photo("74-inside-A");
        int count = 0;
        auto next = [&](double x, double z, CellId destination, const char *label) {
            walk(x*6,z*6,destination);
            go(0,0);
            check(size() == 1 && std::abs(feet().y) < .0001 && player.capsule().grounded, "flat circuit");
            ++count;
            photo(label);
        };
        next(0,-1,r.b,"75-B");
        look({-5,1.3,0}); photo("76-inside-B");
        next(1,0,r.c,"77-C");
        look({0,1.3,-5}); photo("78-inside-C");
        next(0,1,r.d,"79-D");
        look({5,1.3,0}); photo("80-inside-D");
        next(-1,0,r.e,"81-fifth");
        check(count == 4 && cell() != r.a, "four right turns are not a closed walk");
        look({-3, 1.13, 2.5}); photo("82-workshop");
        next(0,-1,r.a,"83-A");
        check(count == 5 && cell() == r.a, "closed after five rooms");
        next(1,0,r.e,"84-back-E");
        next(1,0,r.d,"85-back-D");
        next(0,-1,r.c,"86-back-C");
        next(-1,0,r.b,"87-back-B");
        next(0,1,r.a,"88-back-A");
        walk(-3.7,2); walk(-6,2,0);
        go(-12.5,7); walk(-12.5,13.6); walk(-5,13.6);
        look(marker()); photo("89-home");
        check((marker()-feet()).length() < 4.1 && marker().z > 10, "find the same seal outside");
    }

    void parallax() {
        go(-39, 6);
        look({-39, 4.78, 18});
        photo("35-straight");
        photo("35-paper", true);
        take(scene.glass());
        input(28,-1);
        photo("35-displaced");
        input(61,-1);
        photo("36-side");
        check(held() == scene.glass() && world.entities[held()].pose.frame(0,3) > -35.1,
              "slide the actual pane");
        release();
        go(-39, 6);
        photo("36-without");
        go(-37.11, 6.0);
        look({-38.0, 5.06, 10.7});
        photo("37-screen");
        photo("37-drawing", true);
        walk(-37.11, 10.75);
        walk(-39, 10.75);
        walk(-39, 13.10);
        look({-39, 4.45, 16.8}); photo("38-break");
        const int first = frame;
        look({-39, 5.66, 18.0});
        input(35, 0, 1, 0, true);
        photo("39-try");
        double lowest = feet().y;
        while (frame < first + 180) {
            input(1);
            lowest = std::min(lowest, feet().y);
        }
        check(lowest < 0 && feet().y > 4 && feet().z < 13.35 && size() == .5, "fall and recover on near slope");
        photo("40-recover");
        walk(-39, 10.75);
        walk(-35.22, 10.75);
        look({-35.22, 5.3, 19}); photo("41-whole");
        go(-35.22, 20);
        check(feet().y > 5.67, "continuous incline to gallery");
        look({-26, 7.12, 20}); photo("42-dial");
        go(-25.2, 20); photo("43-through");
        walk(-22.55, 17.25);
        walk(-19, 19.55);
        go(-17.4, 19.55);
        look({0, 4, 0}); photo("44-four-roofs");
        check(std::abs(feet().y - 9.28) < .01, "ascended the sighting platform");
        look({-27, 9.7, 20}); photo("45-return-view");
        go(-15.5, 18.2);
        look({-3.6, 3.75, 2.8}); photo("45-lookout");
        check(feet().y > 9.39 && player.capsule().grounded, "step onto the brass limb without jumping");
        look({-12,0,12.8}); photo("45-home-below");
        walk(-10.7, 18.2);
        input(122);
        check(std::abs(feet().y) < .01 && size() == .5, "returned to the original promenade");
        look({-12, 1, 9}); photo("46-home");
    }
};
} // namespace

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--replay") {
        Journey{}.replay(argv[2]);
        return 0;
    }
    const std::string route = argc > 2 ? argv[2] : "crossing";
    Journey j(argc > 1 ? argv[1] : "");
    j.arrive();
    if (route == "seal") {
        j.sealLoop();
        return 0;
    }
    if (route == "windows") {
        j.windows();
        return 0;
    }
    if (route == "gutter") {
        j.gutter();
        return 0;
    }
    if (route == "stack") {
        j.stack();
        return 0;
    }
    if (route == "circuit") {
        j.circuit();
        return 0;
    }
    if (route == "detours") {
        j.detours();
        return 0;
    }
    j.feed();
    j.doorway();
    if (route == "short") {
        j.shortBeam();
        return 0;
    }
    j.toPress();
    if (route == "follow") {
        j.follow();
        return 0;
    }
    j.drawOut();
    if (route == "stop") {
        j.hardStop();
        return 0;
    }
    if (route == "reverse") {
        j.inverse();
        return 0;
    }
    j.check(route == "crossing", "known route");
    j.bridge();
    j.small();
    j.parallax();
}
