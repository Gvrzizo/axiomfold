#include "game/levels/Eclipse.h"
#include "game/levels/EclipseCity.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {

void Eclipse::load(WorldState& world, PlayerController& player, bool crossing) {
    world.clear();
    print_={};
    bridges_=crossing;
    if(bridges_) {
        crossing_=eclipse::buildCrossing(world,print_);
        reset(world,player);
        return;
    }
    const CellId id = world.addCell("Eclipse");
    auto& cell = world.cells[id];
    cell.daylight = true;
    cell.sunDirection = {.716f,.651f,.256f};
    cell.sunShadowSize = 1536;
    eclipse::buildCity(world);

    // Keep the sun's texel grid fixed around the playable city. The distant
    // skyline would otherwise consume most of the angular resolution.
    const auto sun = cell.sunDirection.toDouble().normalized();
    const auto east = Vec3d{0,1,0}.cross(sun).normalized();
    const auto north = sun.cross(east);
    print_.lightProjection = math::scaleMatrix(1./49,1./49,1./144) *
        math::fromBasisAndOrigin(east,north,-sun,{}).transposed() * math::translation({0,5,8});
    circuit_ = eclipse::buildCircuit(world,print_);
    reset(world, player);
}

void Eclipse::reset(WorldState& world, PlayerController& player) {
    // The single starting pose corresponds to the study at t=.028. In engine
    // coordinates a rightward bearing is negative yaw and forward is -Z.
    if(bridges_) player.reset(world,crossing_.top,crossing_.start,-crossing_.bearing);
    else player.reset(world, 0, {-4.637061,eclipse::landing,37.8204}, -.108396);
    platform::InputState look;
    look.mousePitchDelta = bridges_ ? float(crossing_.pitch) : -.1194665f;
    player.step(world, look, 1./60);
    print_.plate = render::Plate::Composite;
    elapsed_ = 0;
    angle_ = 0;
    if(bridges_) world.entities[crossing_.leaf].pose.frame=eclipse::gatePose(0);
    else world.entities[circuit_.leaf].pose.frame=eclipse::leafPose(0);
    print_.seconds = .35f;
}

void Eclipse::turnPage(int delta) {
    print_.plate = static_cast<render::Plate>((static_cast<int>(print_.plate) + delta + 4) % 4);
}

void Eclipse::step(WorldState& world, PlayerController& player, const platform::InputState& input, double dt) {
    auto walk = input;
    // Continuous walking. Low balustrades keep the long descent reversible.
    walk.jumpPressed = false;
    const float speed = input.shiftDown ? .36f : .78f;
    walk.moveX *= speed;
    walk.moveY *= speed;
    walk.stickLookX = std::clamp(input.stickLookX - .6f*input.rotateYawInput, -1.f, 1.f);
    walk.stickLookY = std::clamp(input.stickLookY + .5f*input.rotatePitchInput, -1.f, 1.f);
    const auto& body=player.capsule();
    const int drive=int(input.grabHeld||input.grabPressed)-int(input.secondaryHeld||input.secondaryPressed);
    if(bridges_ && body.pose.cell==crossing_.span) {
        // Use the heading for this tick, just like PlayerController.
        const auto frame=body.pose.frame*math::rotationY(walk.mouseYawDelta+2.45*dt*walk.stickLookX);
        const auto motion=frame.col(0).xyz()*walk.moveX-frame.col(2).xyz()*walk.moveY;
        angle_=eclipse::pushGate(angle_,dt,frame.col(3).xyz(),body.baseRadius,motion,drive);
        world.entities[crossing_.leaf].pose.frame=eclipse::gatePose(angle_);
    } else if(!bridges_ && body.pose.cell==circuit_.span) {
        angle_=eclipse::sweepLeaf(angle_,drive*dt*1.04,body.pose.frame.col(3).xyz(),body.baseRadius);
        world.entities[circuit_.leaf].pose.frame=eclipse::leafPose(angle_);
    }
    player.step(world, walk, dt);
    elapsed_ += dt;
    print_.seconds = static_cast<float>(elapsed_+.35);
}

render::CameraRenderParams Eclipse::camera(const WorldState& world, const PlayerController& player,
                                           int w, int h) const {
    auto c = player.buildRenderParams(world,w,h,4);
    c.fovYRadians = 2*std::atan(1./(bridges_?1.62:1.984));
    c.nearDist = .09;
    c.farDist = 265.;
    c.projMatrix = math::curvedPerspective(0,c.fovYRadians,double(c.viewportWidth)/c.viewportHeight,
                                           c.nearDist,c.farDist);
    return c;
}

} // namespace axiom::game
