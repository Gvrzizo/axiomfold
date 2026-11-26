#include "game/levels/PrologueLevels.h"

#include "engine/geometry/ArchBuilder.h"
#include "engine/geometry/Primitives.h"
#include "engine/io/ObjCodec.h"

#include <algorithm>
#include <cmath>

namespace axiom::game {

namespace {

constexpr uint32_t kTagMiniArch01 = 101u;
constexpr uint32_t kTagObelisk02 = 200u;

Entity makeStaticWallEntity(
    const std::string& name,
    CellId cell,
    MeshId meshId,
    MaterialId matId,
    const Vec3d& pos,
    double yawRadians = 0.0
) {
    Entity e{};
    e.name = name;
    e.pose.cell = cell;
    e.pose.frame = math::makePoseFrame(0.0, pos, math::rotationY(yawRadians));
    e.meshId = meshId;
    e.materialId = matId;
    e.collidable = true;
    e.grabbable = false;
    return e;
}

void buildSealedBoxEnclosure(
    WorldState& world,
    CellId cell,
    float width,
    float height,
    float length,
    MaterialId floorMat,
    MaterialId wallMat,
    MaterialId ceilMat,
    bool omitNorthWall = false,
    bool omitSouthWall = false,
    bool omitWestWall = false,
    bool omitEastWall = false,
    bool omitFloor = false
) {
    if (!omitFloor) {
        const MeshId floorMesh = world.addMesh("floor_" + std::to_string(cell),
                                               geometry::Primitives::makeBox(width, 0.4f, length, "floor_basalt"));
        world.addEntity(makeStaticWallEntity("floor", cell, floorMesh, floorMat, {0.0, -0.2, 0.0}));
    }

    const MeshId ceilMesh = world.addMesh("ceil_" + std::to_string(cell),
                                          geometry::Primitives::makeBox(width, 0.4f, length, "ceiling_plaster"));
    {
        Entity ceilEnt = makeStaticWallEntity("ceiling", cell, ceilMesh, ceilMat, {0.0, height + 0.2, 0.0});
        ceilEnt.isCeilingShell = true;
        world.addEntity(ceilEnt);
    }

    geometry::WallSpec sideSpec{};
    sideSpec.width = length;
    sideSpec.height = height;
    sideSpec.thickness = 0.36f;
    sideSpec.wallMaterial = "wall_ivory";

    if (!omitWestWall) {
        auto west = geometry::ArchBuilder::buildWall(sideSpec);
        const MeshId westMesh = world.addMesh("west_wall_" + std::to_string(cell), std::move(west.mesh));
        // Local +Z faces +X (into room from x = -width/2): rotationY(+pi/2) maps +Z -> +X!
        Entity wEnt = makeStaticWallEntity("west_wall", cell, westMesh, wallMat, {-0.5 * width, 0.0, 0.0}, +0.5 * math::kPi);
        wEnt.isOuterWallShell = true;
        world.addEntity(wEnt);
    }
    if (!omitEastWall) {
        auto east = geometry::ArchBuilder::buildWall(sideSpec);
        const MeshId eastMesh = world.addMesh("east_wall_" + std::to_string(cell), std::move(east.mesh));
        // Local +Z faces -X (into room from x = +width/2): rotationY(-pi/2) maps +Z -> -X!
        Entity eEnt = makeStaticWallEntity("east_wall", cell, eastMesh, wallMat, {+0.5 * width, 0.0, 0.0}, -0.5 * math::kPi);
        eEnt.isOuterWallShell = true;
        world.addEntity(eEnt);
    }

    geometry::WallSpec endSpec{};
    endSpec.width = width;
    endSpec.height = height;
    endSpec.thickness = 0.36f;
    endSpec.wallMaterial = "wall_ivory";

    if (!omitNorthWall) {
        auto north = geometry::ArchBuilder::buildWall(endSpec);
        const MeshId northMesh = world.addMesh("north_wall_" + std::to_string(cell), std::move(north.mesh));
        // North wall at z = -length/2, +Z faces into room!
        Entity nEnt = makeStaticWallEntity("north_wall", cell, northMesh, wallMat, {0.0, 0.0, -0.5 * length}, 0.0);
        nEnt.isOuterWallShell = true;
        world.addEntity(nEnt);
    }
    if (!omitSouthWall) {
        auto south = geometry::ArchBuilder::buildWall(endSpec);
        const MeshId southMesh = world.addMesh("south_wall_" + std::to_string(cell), std::move(south.mesh));
        // South wall at z = +length/2, rotationY(pi) maps +Z -> -Z (into room)!
        Entity sEnt = makeStaticWallEntity("south_wall", cell, southMesh, wallMat, {0.0, 0.0, +0.5 * length}, math::kPi);
        sEnt.isOuterWallShell = true;
        world.addEntity(sEnt);
    }
}

} // namespace

void PrologueLevels::createCommonPalette(WorldState& world) {
    // Architectural Ivory Metric Wall
    {
        Material m{};
        m.name = "wall_ivory";
        m.baseColor = {0.88f, 0.89f, 0.91f};
        m.gridColor = {0.55f, 0.59f, 0.65f};
        m.gridSpacing = 1.0f;
        m.gridLineWidth = 0.022f;
        m.gridStrength = 0.55f;
        m.specularStrength = 0.14f;
        m.shininess = 24.0f;
        matWallIvory_ = world.addMaterial(m);
    }
    // Dark Basalt Metric Floor
    {
        Material m{};
        m.name = "floor_basalt";
        m.baseColor = {0.16f, 0.18f, 0.22f};
        m.gridColor = {0.0f, 0.56f, 0.68f};
        m.gridSpacing = 1.0f;
        m.gridLineWidth = 0.020f;
        m.gridStrength = 0.52f;
        m.specularStrength = 0.34f;
        m.shininess = 48.0f;
        matFloorBasalt_ = world.addMaterial(m);
    }
    // Ceiling Plaster
    {
        Material m{};
        m.name = "ceiling_plaster";
        m.baseColor = {0.74f, 0.76f, 0.80f};
        m.gridColor = {0.52f, 0.55f, 0.60f};
        m.gridSpacing = 2.0f;
        m.gridLineWidth = 0.025f;
        m.gridStrength = 0.35f;
        m.specularStrength = 0.10f;
        m.shininess = 16.0f;
        world.addMaterial(m);
    }
    // Pedestal OBJ material bindings (`basalt_dark` and `ivory_plaster`)
    {
        Material m{};
        m.name = "basalt_dark";
        m.baseColor = {0.17f, 0.19f, 0.23f};
        m.gridStrength = 0.0f;
        m.specularStrength = 0.36f;
        m.shininess = 52.0f;
        world.addMaterial(m);
    }
    {
        Material m{};
        m.name = "ivory_plaster";
        m.baseColor = {0.86f, 0.88f, 0.91f};
        m.gridColor = {0.62f, 0.65f, 0.70f};
        m.gridSpacing = 0.5f;
        m.gridLineWidth = 0.014f;
        m.gridStrength = 0.30f;
        m.specularStrength = 0.18f;
        m.shininess = 28.0f;
        world.addMaterial(m);
    }
    // Warm Brushed Brass (Miniature Arch & Portal Casings)
    {
        Material m{};
        m.name = "brass_trim";
        m.baseColor = {0.85f, 0.64f, 0.24f};
        m.gridColor = {0.52f, 0.36f, 0.10f};
        m.emissiveColor = {0.06f, 0.04f, 0.01f};
        m.gridSpacing = 0.25f;
        m.gridLineWidth = 0.010f;
        m.gridStrength = 0.32f;
        m.specularStrength = 0.65f;
        m.shininess = 64.0f;
        matBrass_ = world.addMaterial(m);
    }
    // Cyan Forced-Perspective Interactive Relic (`#00E5FF`)
    {
        Material m{};
        m.name = "cyan_relic";
        m.baseColor = {0.14f, 0.78f, 0.94f};
        m.gridColor = {0.86f, 0.98f, 1.0f};
        m.emissiveColor = {0.02f, 0.12f, 0.16f};
        m.gridSpacing = 0.5f;
        m.gridLineWidth = 0.018f;
        m.gridStrength = 0.48f;
        m.specularStrength = 0.45f;
        m.shininess = 42.0f;
        matCyanRelic_ = world.addMaterial(m);
    }
    // Unlit Dashed Outline (`cyan_dash` -> switches to emerald when aligned!)
    {
        Material m{};
        m.name = "cyan_dash";
        m.baseColor = {0.0f, 0.85f, 1.0f};
        m.emissiveColor = {0.0f, 0.35f, 0.45f};
        m.gridStrength = 0.0f;
        m.unlit = true;
        matCyanDash_ = world.addMaterial(m);
    }
    // Emerald Threshold Glow (`#00E676`)
    {
        Material m{};
        m.name = "emerald_glow";
        m.baseColor = {0.05f, 0.90f, 0.48f};
        m.emissiveColor = {0.04f, 0.42f, 0.22f};
        m.gridStrength = 0.0f;
        m.unlit = true;
        matEmeraldGlow_ = world.addMaterial(m);
    }
}

MeshId PrologueLevels::loadOrBuildPedestalMesh(WorldState& world) {
    std::string path = "assets/models/pedestal.obj";
    if (resolveAsset_) {
        path = resolveAsset_(path);
    }
    io::ObjSceneData objData;
    if (io::ObjCodec::loadFile(path, objData)) {
        return world.addMesh("gallery_pedestal_obj", std::move(objData.mesh));
    }
    // Clean procedural fallback if invoked outside repo without assets directory
    return world.addMesh("gallery_pedestal_fallback", geometry::Primitives::makeBox(0.9f, 0.96f, 0.9f, "ivory_plaster"));
}

void PrologueLevels::spawnPlayerAvatar(WorldState& world, PlayerController& player, CellId startCell) {
    geometry::MeshData avatarMesh = geometry::Primitives::makeCylinder(0.28f, 1.45f, 16, "cyan_relic");
    avatarMesh.append(
        geometry::Primitives::makeCone(0.18f, 0.38f, 12, "brass_trim"),
        math::translation({0.0, 0.55, -0.25}) * math::rotationX(-0.5 * math::kPi),
        "gaze_cone",
        "brass_trim"
    );
    const MeshId avatarMeshId = world.addMesh("player_avatar", std::move(avatarMesh));

    Entity avatar{};
    avatar.name = "player_avatar";
    avatar.pose.cell = startCell;
    avatar.meshId = avatarMeshId;
    avatar.materialId = matCyanRelic_;
    avatar.visible = false;
    avatar.collidable = false;
    avatar.grabbable = false;
    const EntityId aid = world.addEntity(avatar);
    player.setPlayerAvatarEntity(aid);
}

void PrologueLevels::loadLevel(
    PrologueLevelId level,
    WorldState& world,
    PlayerController& player,
    PerspectiveGrab& grab
) {
    grab.reset(world);
    world.clear();

    northWallMesh01_ = INVALID_ID;
    miniArchEntity01_ = INVALID_ID;
    exitPortalFwd01_ = INVALID_ID;
    exitPortalBack01_ = INVALID_ID;
    targetDashEntities01_.clear();
    doorAligned01_ = false;
    doorCarved01_ = false;

    obeliskEntity02_ = INVALID_ID;
    bridgeRuneEntities02_.clear();
    bridgePlaced02_ = false;
    prologueCompleted_ = false;

    currentLevel_ = level;
    createCommonPalette(world);

    if (level == PrologueLevelId::Act0_1_DoorInThePalm) {
        buildLevel01(world, player);
    } else {
        buildLevel02(world, player);
    }
}

void PrologueLevels::buildLevel01(WorldState& world, PlayerController& player) {
    levelTitle_ = "ACT 0-1 // DOOR IN THE PALM";
    levelSlug_ = "act0_1_palm_door";
    levelHint_ = "PICK UP THE PALM-SIZED BRASS ARCH, STEP BACK, AND ALIGN IT WITH THE DASHED DOORWAY OUTLINE";

    // Cell 0: Main Euclidean Gallery (10m x 6m x 14m, z in [-7, +7])
    const CellId cellAtrium = world.addCell("Atrium_Of_Scale", 0.0);
    world.cells[cellAtrium].ambientColor = {0.24f, 0.26f, 0.30f};
    world.cells[cellAtrium].fogColor = {0.07f, 0.09f, 0.12f};
    world.cells[cellAtrium].fogDensity = 0.018f;

    // Cell 1: Threshold Sanctuary beyond the carved portal (8m x 5.5m x 10m, z in [-5, +5])
    const CellId cellSanctuary = world.addCell("Threshold_Sanctuary", 0.0);
    world.cells[cellSanctuary].ambientColor = {0.18f, 0.32f, 0.28f};
    world.cells[cellSanctuary].fogColor = {0.04f, 0.12f, 0.10f};
    world.cells[cellSanctuary].fogDensity = 0.022f;

    buildSealedBoxEnclosure(
        world, cellAtrium, 10.0f, 6.0f, 14.0f, matFloorBasalt_, matWallIvory_, matWallIvory_, /*omitNorthWall=*/true
    );

    // Sealed North Wall at z = -7.0 (will be dynamically carved via ArchBuilder when puzzle is solved!)
    geometry::WallSpec sealedNorth{};
    sealedNorth.width = 10.0f;
    sealedNorth.height = 6.0f;
    sealedNorth.thickness = 0.36f;
    sealedNorth.wallMaterial = "wall_ivory";
    sealedNorth.trimMaterial = "brass_trim";
        auto northBuilt = geometry::ArchBuilder::buildWall(sealedNorth);
        northWallMesh01_ = world.addMesh("atrium_north_wall", std::move(northBuilt.mesh));
        Entity nWallEnt = makeStaticWallEntity("atrium_north_wall", cellAtrium, northWallMesh01_, matWallIvory_, {0.0, 0.0, -7.0}, 0.0);
        nWallEnt.isOuterWallShell = true;
        world.addEntity(nWallEnt);

    // Build Cell 1 Sanctuary with matching arched doorway on its South wall (z = +5.0, facing -Z into Sanctuary!)
    buildSealedBoxEnclosure(
        world, cellSanctuary, 8.0f, 5.5f, 10.0f, matFloorBasalt_, matWallIvory_, matWallIvory_, false, /*omitSouthWall=*/true
    );
    {
        geometry::WallSpec sancSouth{};
        sancSouth.width = 8.0f;
        sancSouth.height = 5.5f;
        sancSouth.thickness = 0.36f;
        sancSouth.wallMaterial = "wall_ivory";
        sancSouth.trimMaterial = "brass_trim";
        geometry::WallOpening doorOp{};
        doorOp.name = "sanctuary_entry";
        doorOp.shape = geometry::OpeningShape::RoundArch;
        doorOp.centerX = 0.0f;
        doorOp.bottomY = 0.0f;
        doorOp.width = 2.0f;
        doorOp.height = 3.0f;
        doorOp.archSegments = 14;
        doorOp.trimWidth = 0.16f;
        doorOp.trimDepth = 0.05f;
        sancSouth.openings.push_back(doorOp);

        auto sancBuilt = geometry::ArchBuilder::buildWall(sancSouth);
        const MeshId sancSouthMesh = world.addMesh("sanctuary_south_wall", std::move(sancBuilt.mesh));
        world.addEntity(makeStaticWallEntity("sanctuary_south_wall", cellSanctuary, sancSouthMesh, matWallIvory_, {0.0, 0.0, +5.0}, math::kPi));

        // Pre-register the Stencil Portal pair (initially inactive until player carves the north wall!)
        const Mat4d frameInAtrium = math::translation({0.0, 1.5, -7.0});
        const Mat4d frameInSanctuary = math::makePoseFrame(0.0, {0.0, 1.5, +5.0}, math::rotationY(math::kPi));
        const auto portalPair = world.addPortalPair(
            cellAtrium,
            cellSanctuary,
            frameInAtrium,
            frameInSanctuary,
            sancBuilt.portalAnchors[0].halfExtents,
            sancBuilt.portalAnchors[0].localClipPolygon,
            1.0,
            +1,
            /*active=*/false
        );
        exitPortalFwd01_ = portalPair.first;
        exitPortalBack01_ = portalPair.second;
    }

    // Sanctuary goal beacon monument in Cell 1 (visible through the Stencil Portal as soon as it opens!)
    {
        const MeshId pedMesh = loadOrBuildPedestalMesh(world);
        world.addEntity(makeStaticWallEntity("sanctuary_plinth", cellSanctuary, pedMesh, matWallIvory_, {0.0, 0.0, -2.6}));

        Entity beacon{};
        beacon.name = "sanctuary_beacon";
        beacon.pose.cell = cellSanctuary;
        beacon.pose.frame = math::translation({0.0, 1.85, -2.6});
        beacon.meshId = world.addMesh("sanctuary_octa", geometry::Primitives::makeFrustum(8, 0.45f, 0.12f, 1.2f, "emerald_glow"));
        beacon.materialId = matEmeraldGlow_;
        beacon.collidable = false;
        world.addEntity(beacon);

        // Emerald threshold arch ring at z = -2.6
        Entity ring{};
        ring.name = "sanctuary_arch";
        ring.pose.cell = cellSanctuary;
        ring.pose.frame = math::translation({0.0, 1.8, -3.8});
        ring.meshId = world.addMesh("sanctuary_arch_mesh",
                                    geometry::ArchBuilder::buildStandaloneArch(2.8f, 3.6f, 0.35f, 2.1f, 3.0f,
                                                                               geometry::OpeningShape::RoundArch, 14, "brass_trim"));
        ring.materialId = matBrass_;
        world.addEntity(ring);
    }

    // 1:1 Dashed Doorway Target Outline on the sealed North Wall (z = -6.80, 2.2m wide x 3.1m high)
    {
        const MeshId dashMeshV = world.addMesh("dash_v", geometry::Primitives::makeBox(0.06f, 0.26f, 0.03f, "default"));
        const MeshId dashMeshArch = world.addMesh("dash_a", geometry::Primitives::makeBox(0.24f, 0.06f, 0.03f, "default"));

        auto addDash = [&](const Vec3d& pos, double rollZ, MeshId mid) {
            Entity d{};
            d.name = "target_door_dash";
            d.pose.cell = cellAtrium;
            d.pose.frame = math::makePoseFrame(0.0, pos, math::rotationZ(rollZ));
            d.meshId = mid;
            d.materialId = matCyanDash_;
            d.collidable = false;
            targetDashEntities01_.push_back(world.addEntity(d));
        };

        for (int i = 0; i < 5; ++i) {
            const double y = 0.22 + i * 0.42;
            addDash({-1.08, y, -6.80}, 0.0, dashMeshV);
            addDash({+1.08, y, -6.80}, 0.0, dashMeshV);
        }
        for (int k = 0; k <= 6; ++k) {
            const double angle = math::kPi * (0.08 + 0.84 * static_cast<double>(k) / 6.0);
            const double x = 1.08 * std::cos(angle);
            const double y = 2.02 + 1.08 * std::sin(angle);
            addDash({x, y, -6.80}, angle - 0.5 * math::kPi, dashMeshArch);
        }
    }

    // Central Pedestal (loaded via ObjCodec from assets/models/pedestal.obj!) + Palm-Sized Brass Arch Miniature!
    const MeshId pedestalMesh = loadOrBuildPedestalMesh(world);
    world.addEntity(makeStaticWallEntity("center_pedestal", cellAtrium, pedestalMesh, matWallIvory_, {0.0, 0.0, +1.5}));

    {
        geometry::MeshData palmDoorMesh = geometry::ArchBuilder::buildStandaloneArch(
            0.26f, 0.38f, 0.07f, 0.18f, 0.29f, geometry::OpeningShape::RoundArch, 14, "brass_trim"
        );
        // Add recessed arched door leaf so the palm-sized doorway reads clearly on 1024x768 and grabs effortlessly!
        palmDoorMesh.append(
            geometry::Primitives::makeBox(0.19f, 0.30f, 0.022f, "cyan_relic"),
            math::translation({0.0, -0.02, 0.0}),
            "door_leaf",
            "cyan_relic"
        );

        Entity miniArch{};
        miniArch.name = "palm_brass_arch";
        miniArch.pose.cell = cellAtrium;
        miniArch.pose.frame = math::translation({0.0, 1.15, +1.5});
        miniArch.pose.uniformScale = 1.0;
        miniArch.meshId = world.addMesh("mini_brass_arch_mesh", std::move(palmDoorMesh));
        miniArch.materialId = matBrass_;
        miniArch.collidable = true;
        miniArch.grabbable = true;
        miniArch.gameplayTag = kTagMiniArch01;
        miniArchEntity01_ = world.addEntity(miniArch);
    }

    // Six Canonical Primitive Study Blocks arranged on flanking gallery plinths (all grabbable!)
    struct PrimitiveShowcase {
        const char* name;
        Vec3d pedestalPos;
        MeshId meshId;
        double halfH;
    };
    const PrimitiveShowcase items[6] = {
        {"prim_box", {-3.4, 0.0, +2.6}, world.addMesh("prim_box", geometry::Primitives::makeBox(0.34f, 0.34f, 0.34f, "cyan_relic")), 0.17},
        {"prim_sphere", {-3.4, 0.0, +0.0}, world.addMesh("prim_sphere", geometry::Primitives::makeSphere(0.20f, 24, 16, "cyan_relic")), 0.20},
        {"prim_cylinder", {-3.4, 0.0, -2.6}, world.addMesh("prim_cyl", geometry::Primitives::makeCylinder(0.18f, 0.38f, 24, "cyan_relic")), 0.19},
        {"prim_cone", {+3.4, 0.0, +2.6}, world.addMesh("prim_cone", geometry::Primitives::makeCone(0.21f, 0.42f, 24, "cyan_relic")), 0.21},
        {"prim_hex_prism", {+3.4, 0.0, +0.0}, world.addMesh("prim_prism6", geometry::Primitives::makePrism(6, 0.21f, 0.38f, "cyan_relic")), 0.19},
        {"prim_oct_frustum", {+3.4, 0.0, -2.6}, world.addMesh("prim_frust8", geometry::Primitives::makeFrustum(8, 0.23f, 0.12f, 0.38f, "cyan_relic")), 0.19},
    };
    for (const auto& item : items) {
        world.addEntity(makeStaticWallEntity(std::string(item.name) + "_pedestal", cellAtrium, pedestalMesh, matWallIvory_, item.pedestalPos));
        Entity prop{};
        prop.name = item.name;
        prop.pose.cell = cellAtrium;
        prop.pose.frame = math::translation({item.pedestalPos.x, 0.96 + item.halfH, item.pedestalPos.z});
        prop.meshId = item.meshId;
        prop.materialId = matCyanRelic_;
        prop.collidable = true;
        prop.grabbable = true;
        world.addEntity(prop);
    }

    // Gallery & Sanctuary Point Lights
    world.addLight({cellAtrium, {0.0f, 4.9f, +2.2f}, {1.0f, 0.98f, 0.94f}, 1.45f, 22.0f});
    world.addLight({cellAtrium, {0.0f, 4.6f, -4.5f}, {0.86f, 0.95f, 1.0f}, 1.25f, 20.0f});
    world.addLight({cellSanctuary, {0.0f, 4.3f, +0.5f}, {0.55f, 1.0f, 0.80f}, 1.55f, 20.0f});
    world.addLight({cellSanctuary, {0.0f, 3.8f, -3.2f}, {1.0f, 0.92f, 0.72f}, 1.20f, 16.0f});

    player.reset(world, cellAtrium, {0.0, 0.0, +4.8}, 0.0);
    spawnPlayerAvatar(world, player, cellAtrium);
}

void PrologueLevels::carveNorthWallAndOpenPortal01(WorldState& world) {
    if (doorCarved01_) {
        return;
    }
    doorCarved01_ = true;

    // Rebuild North Wall mesh dynamically via ArchBuilder with a real 2.0m x 3.0m RoundArch doorway!
    geometry::WallSpec carvedNorth{};
    carvedNorth.width = 10.0f;
    carvedNorth.height = 6.0f;
    carvedNorth.thickness = 0.36f;
    carvedNorth.wallMaterial = "wall_ivory";
    carvedNorth.trimMaterial = "brass_trim";

    geometry::WallOpening doorOp{};
    doorOp.name = "atrium_breach_door";
    doorOp.shape = geometry::OpeningShape::RoundArch;
    doorOp.centerX = 0.0f;
    doorOp.bottomY = 0.0f;
    doorOp.width = 2.0f;
    doorOp.height = 3.0f;
    doorOp.archSegments = 14;
    doorOp.trimWidth = 0.18f;
    doorOp.trimDepth = 0.06f;
    carvedNorth.openings.push_back(doorOp);

    auto carved = geometry::ArchBuilder::buildWall(carvedNorth);
    world.updateMesh(northWallMesh01_, std::move(carved.mesh));

    // Hide the proxy miniature arch & dashed target outline, and activate the bidirectional Stencil Portal!
    if (miniArchEntity01_ < world.entities.size()) {
        world.entities[miniArchEntity01_].visible = false;
        world.entities[miniArchEntity01_].collidable = false;
        world.entities[miniArchEntity01_].grabbable = false;
    }
    for (EntityId did : targetDashEntities01_) {
        if (did < world.entities.size()) {
            world.entities[did].visible = false;
        }
    }
    if (exitPortalFwd01_ < world.portals.size()) world.portals[exitPortalFwd01_].active = true;
    if (exitPortalBack01_ < world.portals.size()) world.portals[exitPortalBack01_].active = true;

    levelHint_ = "PORTAL CARVED! WALK THROUGH THE BRASS ARCHWAY INTO THE THRESHOLD SANCTUARY";
}

void PrologueLevels::buildLevel02(WorldState& world, PlayerController& player) {
    levelTitle_ = "ACT 0-2 // THROUGH THE LOOKING FRAME";
    levelSlug_ = "act0_2_looking_frame";
    levelHint_ = "PEER THROUGH THE SMALL LEFT WINDOW TO GRAB THE 15M OBELISK, SHRINK IT INWARD, THEN BRIDGE THE 8M ABYSS";

    // Cell 0: Fractured Nave (12m wide x 8m high x 22m long, split by 8m chasm z in [-4, +4])
    const CellId cellNave = world.addCell("Fractured_Nave", 0.0);
    world.cells[cellNave].ambientColor = {0.22f, 0.24f, 0.29f};
    world.cells[cellNave].fogColor = {0.05f, 0.07f, 0.10f};
    world.cells[cellNave].fogDensity = 0.016f;

    // Cell 1: Cyclopean Obelisk Courtyard behind the 0.6m x 0.6m observation window
    const CellId cellCourtyard = world.addCell("Obelisk_Courtyard", 0.0);
    world.cells[cellCourtyard].ambientColor = {0.28f, 0.27f, 0.24f};
    world.cells[cellCourtyard].fogColor = {0.09f, 0.11f, 0.15f};
    world.cells[cellCourtyard].fogDensity = 0.010f;

    // Cell 2: Victory Sanctuary across the 8m chasm
    const CellId cellGoal = world.addCell("Sanctuary_Of_The_Fold", 0.0);
    world.cells[cellGoal].ambientColor = {0.18f, 0.34f, 0.30f};
    world.cells[cellGoal].fogColor = {0.04f, 0.13f, 0.11f};
    world.cells[cellGoal].fogDensity = 0.020f;

    // South Platform (z in [+4.0, +11.0]) & North Platform (z in [-11.0, -4.0]) + Abyssal Pit walls
    const MeshId platMesh = world.addMesh("nave_platform", geometry::Primitives::makeBox(12.0f, 0.6f, 7.0f, "floor_basalt"));
    world.addEntity(makeStaticWallEntity("south_platform", cellNave, platMesh, matFloorBasalt_, {0.0, -0.3, +7.5}));
    world.addEntity(makeStaticWallEntity("north_platform", cellNave, platMesh, matFloorBasalt_, {0.0, -0.3, -7.5}));

    // Abyssal chasm walls plunging down to y = -9.0 so the 8m gap looks dramatic and architectural
    const MeshId pitFaceMesh = world.addMesh("chasm_wall", geometry::Primitives::makeBox(12.0f, 9.0f, 0.4f, "wall_ivory"));
    world.addEntity(makeStaticWallEntity("south_chasm_cliff", cellNave, pitFaceMesh, matWallIvory_, {0.0, -4.8, +4.0}));
    world.addEntity(makeStaticWallEntity("north_chasm_cliff", cellNave, pitFaceMesh, matWallIvory_, {0.0, -4.8, -4.0}));
    const MeshId pitBottomMesh = world.addMesh("chasm_bottom", geometry::Primitives::makeBox(12.0f, 0.4f, 8.4f, "floor_basalt"));
    world.addEntity(makeStaticWallEntity("chasm_bottom", cellNave, pitBottomMesh, matFloorBasalt_, {0.0, -9.2, 0.0}));

    // Bridge abutment guide strips on both lips of the 8m chasm (z = +3.92 and z = -3.92)
    const MeshId runeMesh = world.addMesh("bridge_rune", geometry::Primitives::makeBox(2.6f, 0.06f, 0.16f, "default"));
    {
        Entity rSouth = makeStaticWallEntity("south_bridge_rune", cellNave, runeMesh, matCyanDash_, {0.0, 0.02, +3.90});
        rSouth.collidable = false;
        bridgeRuneEntities02_.push_back(world.addEntity(rSouth));

        Entity rNorth = makeStaticWallEntity("north_bridge_rune", cellNave, runeMesh, matCyanDash_, {0.0, 0.02, -3.90});
        rNorth.collidable = false;
        bridgeRuneEntities02_.push_back(world.addEntity(rNorth));
    }

    // Nave Ceiling, South Wall, East Wall (omit West Wall & North Wall for custom ArchBuilder openings!)
    buildSealedBoxEnclosure(
        world, cellNave, 12.0f, 8.0f, 22.0f, matFloorBasalt_, matWallIvory_, matWallIvory_,
        /*omitNorth=*/true, /*omitSouth=*/false, /*omitWest=*/true, /*omitEast=*/false, /*omitFloor=*/true
    );

    // West Wall of Nave (x = -6.0, length 22m -> local X in [-11, +11]; rotationY(+pi/2) maps local +X -> -Z, local -X -> +Z!)
    // Let's verify: with rotationY(+pi/2), local (cx, y, 0) maps to (0, y, -cx) + (-6, 0, 0) = (-6, y, -cx)!
    // So to place the 0.6m x 0.6m window at z = +7.2 on the South Platform, set `centerX = -7.2f`!
    geometry::ArchWallResult westNaveBuilt;
    {
        geometry::WallSpec westSpec{};
        westSpec.width = 22.0f;
        westSpec.height = 8.0f;
        westSpec.thickness = 0.36f;
        westSpec.wallMaterial = "wall_ivory";
        westSpec.trimMaterial = "brass_trim";

        geometry::WallOpening winOp{};
        winOp.name = "observation_window";
        winOp.shape = geometry::OpeningShape::Rect;
        winOp.centerX = -7.2f; // maps to world z = +7.2 on South Platform!
        winOp.bottomY = 1.26f; // window center at y = 1.56m (player eye level!)
        winOp.width = 0.60f;
        winOp.height = 0.60f;
        winOp.trimWidth = 0.12f;
        winOp.trimDepth = 0.05f;
        westSpec.openings.push_back(winOp);

        westNaveBuilt = geometry::ArchBuilder::buildWall(westSpec);
        const MeshId westMesh = world.addMesh("nave_west_window_wall", std::move(westNaveBuilt.mesh));
        Entity westWallEnt = makeStaticWallEntity("nave_west_wall", cellNave, westMesh, matWallIvory_, {-6.0, 0.0, 0.0}, +0.5 * math::kPi);
        westWallEnt.isOuterWallShell = true;
        world.addEntity(westWallEnt);
    }

    // Build Cell 1 (Obelisk Courtyard: sunken monumental hall floor at y = -5.0 so the 15m Obelisk rises from -5m to +10m!)
    {
        const MeshId cFloor = world.addMesh("court_floor", geometry::Primitives::makeBox(24.0f, 0.5f, 28.0f, "floor_basalt"));
        world.addEntity(makeStaticWallEntity("court_floor", cellCourtyard, cFloor, matFloorBasalt_, {0.0, -5.25, 0.0}));
        const MeshId cCeil = world.addMesh("court_ceil", geometry::Primitives::makeBox(24.0f, 0.5f, 28.0f, "ceiling_plaster"));
        world.addEntity(makeStaticWallEntity("court_ceil", cellCourtyard, cCeil, matWallIvory_, {0.0, 18.25, 0.0}));

        geometry::WallSpec sideW{28.0f, 23.0f, 0.36f, "wall_ivory", "brass_trim", {}};
        const MeshId cWest = world.addMesh("court_west", geometry::ArchBuilder::buildWall(sideW).mesh);
        world.addEntity(makeStaticWallEntity("court_west", cellCourtyard, cWest, matWallIvory_, {-12.0, -5.0, 0.0}, +0.5 * math::kPi));

        geometry::WallSpec endW{24.0f, 23.0f, 0.36f, "wall_ivory", "brass_trim", {}};
        const MeshId cNorth = world.addMesh("court_north", geometry::ArchBuilder::buildWall(endW).mesh);
        world.addEntity(makeStaticWallEntity("court_north", cellCourtyard, cNorth, matWallIvory_, {0.0, -5.0, -14.0}, 0.0));
        const MeshId cSouth = world.addMesh("court_south", geometry::ArchBuilder::buildWall(endW).mesh);
        world.addEntity(makeStaticWallEntity("court_south", cellCourtyard, cSouth, matWallIvory_, {0.0, -5.0, +14.0}, math::kPi));
    }
    {
        geometry::WallSpec eastCourtSpec{};
        eastCourtSpec.width = 28.0f;
        eastCourtSpec.height = 23.0f;
        eastCourtSpec.thickness = 0.36f;
        eastCourtSpec.wallMaterial = "wall_ivory";
        eastCourtSpec.trimMaterial = "brass_trim";

        geometry::WallOpening winOp{};
        winOp.name = "courtyard_window";
        winOp.shape = geometry::OpeningShape::Rect;
        winOp.centerX = 0.0f;
        winOp.bottomY = 6.26f; // -5.0 + 6.26 = 1.26 -> window center at y = 1.56!
        winOp.width = 0.60f;
        winOp.height = 0.60f;
        winOp.trimWidth = 0.12f;
        winOp.trimDepth = 0.05f;
        eastCourtSpec.openings.push_back(winOp);

        auto eastCourtBuilt = geometry::ArchBuilder::buildWall(eastCourtSpec);
        const MeshId eastCourtMesh = world.addMesh("courtyard_east_wall", std::move(eastCourtBuilt.mesh));
        // East wall at x = +12.0, rotationY(-pi/2) maps local +Z -> -X (into Courtyard!)
        world.addEntity(makeStaticWallEntity("courtyard_east_wall", cellCourtyard, eastCourtMesh, matWallIvory_, {+12.0, -5.0, 0.0}, -0.5 * math::kPi));

        // Connect the 0.6m x 0.6m Observation Window Portal between Cell 0 and Cell 1!
        const Mat4d winFrameInNave = math::makePoseFrame(0.0, {-6.0, 1.56, +7.2}, math::rotationY(+0.5 * math::kPi));
        const Mat4d winFrameInCourt = math::makePoseFrame(0.0, {+12.0, 1.56, 0.0}, math::rotationY(-0.5 * math::kPi));
        world.addPortalPair(
            cellNave,
            cellCourtyard,
            winFrameInNave,
            winFrameInCourt,
            westNaveBuilt.portalAnchors[0].halfExtents,
            westNaveBuilt.portalAnchors[0].localClipPolygon,
            1.0,
            +1,
            /*active=*/true
        );
    }

    // Colossal 15.0m Tall Four-Sided Truncated Pyramid Obelisk in Cell 1 (11.2m behind the window at x = +0.8, y in [-5.0, +10.0], center y = +2.5!)
    {
        Entity obelisk{};
        obelisk.name = "colossal_obelisk_frustum";
        obelisk.pose.cell = cellCourtyard;
        obelisk.pose.frame = math::translation({+0.8, 2.50, 0.0});
        obelisk.pose.uniformScale = 1.0;
        obelisk.meshId = world.addMesh(
            "obelisk_15m_mesh",
            geometry::Primitives::makeFrustum(4, 1.05f, 0.68f, 15.0f, "cyan_relic")
        );
        obelisk.materialId = matCyanRelic_;
        obelisk.collidable = true;
        obelisk.grabbable = true;
        obelisk.gameplayTag = kTagObelisk02;
        obeliskEntity02_ = world.addEntity(obelisk);

        // Decorative stepped stone plinth around obelisk base in Courtyard
        const MeshId plinthMesh = world.addMesh("obelisk_plinth", geometry::Primitives::makeBox(3.4f, 0.40f, 3.4f, "basalt_dark"));
        world.addEntity(makeStaticWallEntity("obelisk_plinth", cellCourtyard, plinthMesh, matFloorBasalt_, {+0.8, -4.80, 0.0}));
    }

    // North Wall of Nave (z = -11.0) with Exit Archway Portal into Cell 2 (Victory Sanctuary)!
    {
        geometry::WallSpec northNaveSpec{};
        northNaveSpec.width = 12.0f;
        northNaveSpec.height = 8.0f;
        northNaveSpec.thickness = 0.36f;
        northNaveSpec.wallMaterial = "wall_ivory";
        northNaveSpec.trimMaterial = "brass_trim";

        geometry::WallOpening exitDoor{};
        exitDoor.name = "nave_exit_arch";
        exitDoor.shape = geometry::OpeningShape::RoundArch;
        exitDoor.centerX = 0.0f;
        exitDoor.bottomY = 0.0f;
        exitDoor.width = 2.2f;
        exitDoor.height = 3.4f;
        exitDoor.archSegments = 14;
        exitDoor.trimWidth = 0.18f;
        exitDoor.trimDepth = 0.06f;
        northNaveSpec.openings.push_back(exitDoor);

        auto northBuilt = geometry::ArchBuilder::buildWall(northNaveSpec);
        const MeshId northMesh = world.addMesh("nave_north_exit_wall", std::move(northBuilt.mesh));
        Entity northWallEnt = makeStaticWallEntity("nave_north_wall", cellNave, northMesh, matWallIvory_, {0.0, 0.0, -11.0}, 0.0);
        northWallEnt.isOuterWallShell = true;
        world.addEntity(northWallEnt);

        // Build Cell 2 Victory Sanctuary
        buildSealedBoxEnclosure(
            world, cellGoal, 8.0f, 6.0f, 10.0f, matFloorBasalt_, matWallIvory_, matWallIvory_, false, /*omitSouth=*/true
        );
        geometry::WallSpec goalSouthSpec = northNaveSpec;
        goalSouthSpec.width = 8.0f;
        goalSouthSpec.height = 6.0f;
        auto goalSouthBuilt = geometry::ArchBuilder::buildWall(goalSouthSpec);
        const MeshId goalSouthMesh = world.addMesh("goal_south_wall", std::move(goalSouthBuilt.mesh));
        world.addEntity(makeStaticWallEntity("goal_south_wall", cellGoal, goalSouthMesh, matWallIvory_, {0.0, 0.0, +5.0}, math::kPi));

        world.addPortalPair(
            cellNave,
            cellGoal,
            math::translation({0.0, 1.7, -11.0}),
            math::makePoseFrame(0.0, {0.0, 1.7, +5.0}, math::rotationY(math::kPi)),
            northBuilt.portalAnchors[0].halfExtents,
            northBuilt.portalAnchors[0].localClipPolygon,
            1.0,
            +1,
            /*active=*/true
        );

        const MeshId pedMesh = loadOrBuildPedestalMesh(world);
        world.addEntity(makeStaticWallEntity("goal_pedestal", cellGoal, pedMesh, matWallIvory_, {0.0, 0.0, -2.2}));
        Entity crown{};
        crown.name = "prologue_victory_prism";
        crown.pose.cell = cellGoal;
        crown.pose.frame = math::translation({0.0, 1.75, -2.2});
        crown.meshId = world.addMesh("goal_prism", geometry::Primitives::makePrism(6, 0.42f, 1.1f, "emerald_glow"));
        crown.materialId = matEmeraldGlow_;
        crown.collidable = false;
        world.addEntity(crown);
    }

    // Lights across all 3 cells
    world.addLight({cellNave, {0.0f, 6.6f, +7.2f}, {1.0f, 0.97f, 0.92f}, 1.65f, 26.0f});
    world.addLight({cellNave, {0.0f, 6.6f, -7.2f}, {0.82f, 0.96f, 1.0f}, 1.55f, 26.0f});
    world.addLight({cellCourtyard, {+6.5f, 5.5f, +3.5f}, {1.0f, 0.96f, 0.88f}, 2.40f, 36.0f});
    world.addLight({cellCourtyard, {+5.5f, -0.5f, -3.5f}, {0.75f, 0.92f, 1.0f}, 1.85f, 32.0f});
    world.addLight({cellGoal, {0.0f, 4.8f, -1.0f}, {0.50f, 1.0f, 0.80f}, 1.65f, 20.0f});

    // Spawn player on South Platform so both the 8m chasm & left 0.6m x 0.6m window are visible at first glance!
    player.reset(world, cellNave, {+2.0, 0.0, +9.2}, 0.66);
    spawnPlayerAvatar(world, player, cellNave);
}

bool PrologueLevels::step(
    WorldState& world,
    PlayerController& player,
    PerspectiveGrab& grab,
    double /*dt*/,
    std::string* outEventToast
) {
    if (currentLevel_ == PrologueLevelId::Act0_1_DoorInThePalm) {
        if (!doorCarved01_ && miniArchEntity01_ < world.entities.size()) {
            const Entity& arch = world.entities[miniArchEntity01_];
            const Vec3d p = arch.pose.frame.col(3).xyz();
            const double scaledHeight = 0.36 * arch.pose.uniformScale;

            // Check if miniature arch is aimed/placed against the North Wall target outline at ~1:1 door scale!
            const bool alignedNow =
                (arch.pose.cell == 0) &&
                (std::abs(p.x) <= 1.35) &&
                (p.y >= 0.70 && p.y <= 2.65) &&
                (p.z <= -5.10) &&
                (scaledHeight >= 2.05 && scaledHeight <= 4.60);

            if (alignedNow != doorAligned01_) {
                doorAligned01_ = alignedNow;
                const MaterialId dashMat = alignedNow ? matEmeraldGlow_ : matCyanDash_;
                for (EntityId did : targetDashEntities01_) {
                    if (did < world.entities.size()) {
                        world.entities[did].materialId = dashMat;
                    }
                }
            }

            if (grab.isHolding() && grab.heldEntity() == miniArchEntity01_) {
                if (alignedNow) {
                    levelHint_ = "OUTLINE LOCKED (1:1 SCALE)! RELEASE [LMB/R1] TO CARVE REAL PORTAL DOORWAY";
                } else if (p.z <= -5.10 && scaledHeight < 2.05) {
                    levelHint_ = "ARCH TOO SMALL ON RETINA! RELEASE, WALK CLOSER TO THE MINI ARCH, THEN GRAB & STEP BACK";
                } else {
                    levelHint_ = "STEP BACK AND AIM THE ARCH AT THE DASHED DOORWAY FRAME UNTIL IT TURNS EMERALD";
                }
            }

            // Trigger architectural portal breach when released while aligned!
            if (grab.justReleasedEntity() == miniArchEntity01_ && alignedNow) {
                carveNorthWallAndOpenPortal01(world);
                if (outEventToast) {
                    *outEventToast = "AXIOM BREACHED // REAL PORTAL CARVED IN NORTH WALL";
                }
            }
        }

        // Check transition into Act 0-2 when player walks through the portal into Cell 1 Sanctuary!
        if (doorCarved01_ && player.capsule().pose.cell == 1) {
            const Vec3d feet = player.capsule().pose.frame.col(3).xyz();
            if (feet.z < +2.2) {
                loadLevel(PrologueLevelId::Act0_2_ThroughTheLookingFrame, world, player, grab);
                if (outEventToast) {
                    *outEventToast = "ENTERING ACT 0-2 // THROUGH THE LOOKING FRAME";
                }
                return true;
            }
        }
    } else if (currentLevel_ == PrologueLevelId::Act0_2_ThroughTheLookingFrame) {
        // Safety respawn if player jumps into the 8m bottomless chasm before placing a bridge!
        if (player.capsule().pose.cell == 0) {
            const Vec3d feet = player.capsule().pose.frame.col(3).xyz();
            if (feet.y < -4.5) {
                player.mutableCapsule().pose.frame = math::makePoseFrame(0.0, {0.0, 0.05, +8.4}, math::rotationY(0.0));
                player.mutableCapsule().velocity = {0.0, 0.0, 0.0};
                if (outEventToast) {
                    *outEventToast = "RESPAWNED ON SOUTH PLATFORM";
                }
            }
        }

        if (obeliskEntity02_ < world.entities.size()) {
            Entity& ob = world.entities[obeliskEntity02_];
            // If player aims across the chasm toward the North Exit Portal, prevent the giant monolith from hopping into Cell 2!
            if (grab.isHolding() && grab.heldEntity() == obeliskEntity02_ &&
                player.capsule().pose.cell == 0 && ob.pose.cell == 2) {
                world.relocateEntityCell(obeliskEntity02_, 0);
                ob.pose.frame = math::makePoseFrame(0.0, {0.0, 0.8, -1.5}, ob.pose.frame);
            }

            const Vec3d pos = ob.pose.frame.col(3).xyz();
            const double scaledLength = 15.0 * ob.pose.uniformScale;

            const bool spansChasm =
                ((ob.pose.cell == 0 && pos.z >= -10.8 && pos.z <= +4.2) ||
                 (ob.pose.cell == 2 && player.capsule().pose.cell == 0)) &&
                (std::abs(pos.x) <= 4.8) &&
                (scaledLength >= 8.2);

            if (grab.isHolding() && grab.heldEntity() == obeliskEntity02_) {
                if (ob.pose.cell == 1) {
                    levelHint_ = "KEEP HOLDING AND BACK AWAY / LOOK AT YOUR FLOOR TO PULL THE OBELISK THROUGH THE WINDOW";
                } else if (spansChasm) {
                    levelHint_ = "BRIDGE SPAN LOCKED! RELEASE [LMB/R1] TO SEAT MONOLITH ACROSS THE 8M CHASM";
                } else {
                    levelHint_ = "RELEASE ON FLOOR TO SHRINK, OR STEP CLOSER & AIM ACROSS THE 8M CHASM TO ENLARGE";
                }
            }

            // Highlight chasm runes when ready to seat bridge
            const MaterialId runeMat = (spansChasm || bridgePlaced02_) ? matEmeraldGlow_ : matCyanDash_;
            for (EntityId rid : bridgeRuneEntities02_) {
                if (rid < world.entities.size()) {
                    world.entities[rid].materialId = runeMat;
                }
            }

            // Seat level walkable stone bridge when released spanning the 8m chasm!
            if (grab.justReleasedEntity() == obeliskEntity02_ && spansChasm) {
                if (ob.pose.cell != 0) {
                    world.relocateEntityCell(obeliskEntity02_, 0);
                }
                bridgePlaced02_ = true;
                // Clamp bridge length to [9.6m, 11.4m] so both ends rest solidly on the South & North platforms
                // while leaving ample plaza clearance in front of the z = -11.0 Sanctuary Portal!
                ob.pose.uniformScale = std::clamp(ob.pose.uniformScale, 9.6 / 15.0, 11.4 / 15.0);
                // Note: makeFrustum(4, 1.05, 0.68, 15.0) rotated by pi/4 has flat face half-thickness = r * cos(pi/4)!
                // Top cap half-thickness = 0.68 * 0.7071 = 0.481, bottom cap = 1.05 * 0.7071 = 0.742 -> mid = 0.611 * scale!
                const double midFaceHalfThick = 0.612 * ob.pose.uniformScale;
                const double clampedX = std::clamp(pos.x, -3.0, +3.0);
                const Mat4d flatBridgeRot = math::fromBasisAndOrigin(
                    {1.0, 0.0, 0.0},
                    {0.0, 0.0, -1.0}, // 15m frustum +Y axis spans straight along -Z across chasm!
                    {0.0, 1.0, 0.0},
                    {0.0, 0.0, 0.0}
                );
                ob.pose.frame = math::makePoseFrame(0.0, {clampedX, -midFaceHalfThick + 0.06, 0.0}, flatBridgeRot);
                levelHint_ = "MONOLITH BRIDGE SEATED! WALK ACROSS THE CHASM INTO THE SANCTUARY ARCHWAY";
                if (outEventToast) {
                    *outEventToast = "MONOLITH SEATED // 8M ABYSS BRIDGED";
                }
            }
        }

        // Check Prologue completion when player crosses the bridge into Cell 2 Victory Sanctuary!
        if (!prologueCompleted_ && player.capsule().pose.cell == 2) {
            const Vec3d feet = player.capsule().pose.frame.col(3).xyz();
            if (feet.z < +3.2) {
                prologueCompleted_ = true;
                levelHint_ = "M1 PROLOGUE COMPLETE! PRESS [F1] FOR ARCHITECT ORBIT / OBJ EXPORT, OR [1]/[2] TO REPLAY";
                if (outEventToast) {
                    *outEventToast = "M1 PROLOGUE COMPLETE // SANCTUARY OF THE FOLD REACHED!";
                }
                return true;
            }
        }
    }

    return false;
}

} // namespace axiom::game
