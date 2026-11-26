#pragma once

#include "engine/world/WorldState.h"
#include "game/mechanics/PerspectiveGrab.h"
#include "game/player/PlayerController.h"

#include <functional>
#include <string>

namespace axiom::game {

enum class PrologueLevelId : int {
    Act0_1_DoorInThePalm = 0,
    Act0_2_ThroughTheLookingFrame = 1,
};

class PrologueLevels {
public:
    using AssetPathResolver = std::function<std::string(const std::string&)>;

    void setAssetResolver(AssetPathResolver resolver) { resolveAsset_ = std::move(resolver); }

    void loadLevel(PrologueLevelId level, WorldState& world, PlayerController& player, PerspectiveGrab& grab);

    // Steps level-specific puzzle triggers (archway alignment & live ArchBuilder wall carving in 0-1,
    // cross-window obelisk bridge seating & abyss respawn in 0-2, and victory portal transitions).
    // Returns true if the level just completed and transitioned!
    bool step(
        WorldState& world,
        PlayerController& player,
        PerspectiveGrab& grab,
        double dt,
        std::string* outEventToast = nullptr
    );

    PrologueLevelId currentLevel() const { return currentLevel_; }
    const std::string& levelTitle() const { return levelTitle_; }
    const std::string& levelSlug() const { return levelSlug_; }
    const std::string& levelHint() const { return levelHint_; }

    bool isDoorCarved01() const { return doorCarved01_; }
    bool isBridgePlaced02() const { return bridgePlaced02_; }
    bool isPrologueCompleted() const { return prologueCompleted_; }

private:
    AssetPathResolver resolveAsset_;
    PrologueLevelId currentLevel_ = PrologueLevelId::Act0_1_DoorInThePalm;
    std::string levelTitle_;
    std::string levelSlug_;
    std::string levelHint_;

    // Shared material IDs per loaded level
    MaterialId matWallIvory_ = INVALID_ID;
    MaterialId matFloorBasalt_ = INVALID_ID;
    MaterialId matBrass_ = INVALID_ID;
    MaterialId matCyanRelic_ = INVALID_ID;
    MaterialId matEmeraldGlow_ = INVALID_ID;
    MaterialId matCyanDash_ = INVALID_ID;

    // Level 0-1 state
    MeshId northWallMesh01_ = INVALID_ID;
    EntityId miniArchEntity01_ = INVALID_ID;
    PortalId exitPortalFwd01_ = INVALID_ID;
    PortalId exitPortalBack01_ = INVALID_ID;
    std::vector<EntityId> targetDashEntities01_;
    bool doorAligned01_ = false;
    bool doorCarved01_ = false;

    // Level 0-2 state
    EntityId obeliskEntity02_ = INVALID_ID;
    std::vector<EntityId> bridgeRuneEntities02_;
    bool bridgePlaced02_ = false;
    bool prologueCompleted_ = false;

    void createCommonPalette(WorldState& world);
    MeshId loadOrBuildPedestalMesh(WorldState& world);
    void spawnPlayerAvatar(WorldState& world, PlayerController& player, CellId startCell);

    void buildLevel01(WorldState& world, PlayerController& player);
    void buildLevel02(WorldState& world, PlayerController& player);

    void carveNorthWallAndOpenPortal01(WorldState& world);
};

} // namespace axiom::game
