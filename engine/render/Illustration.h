#pragma once

#include "engine/world/WorldState.h"

namespace axiom::render {

enum class Plate { Day, Night, Silhouette, Composite };
enum Pigment : unsigned { Ivory, Cobalt, Vermilion, Gold, Ink, Ochre, Silk, Bird, Water, Porcelain, Indigo };

// Outside, each upright walking chart embeds into one shared city. Inside,
// virtual cameras see separate rooms through the same apertures as the body.
enum class Lens { Paper, Window, Reverse, Well, Split, Night, Threshold, Quay, Estuary };
struct PrintChart {
    Lens lens = Lens::Paper;
    bool exterior = false;
    CellId city = 0; // shadow source and shared exterior group
    Mat4d toCity = Mat4d::identity();
    Vec3f center{};
    Vec2f half{};
    Vec3f secondCenter{};
    Vec2f secondHalf{};
    Vec2f solarSlope{.211f,.021f};
    float solarRadius = .118f;
    // Furthest parapet in front of the silhouetted skyline (city-space Z).
    float silhouetteZ = 0;
    bool exposedEntrance = false;
};

struct Illustration {
    Plate plate = Plate::Composite;
    float seconds = 0;
    bool quiet = false;
    std::vector<PrintChart> charts;
    Mat4d lightProjection;
};

} // namespace axiom::render
