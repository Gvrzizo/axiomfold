#include "engine/world/WorldState.h"

#include <algorithm>

namespace axiom {

namespace {

std::vector<Vec3f> makeRectClipPolygon(const Vec2f& halfExtents) {
    return {
        {-halfExtents.x, -halfExtents.y, 0.0f},
        {+halfExtents.x, -halfExtents.y, 0.0f},
        {+halfExtents.x, +halfExtents.y, 0.0f},
        {-halfExtents.x, +halfExtents.y, 0.0f},
    };
}

} // namespace

void PortalEdge::recomputeMatrices() {
    srcToDstMatrix = math::computePortalSrcToDst(srcFrame, dstFrame, scaleRatio, chiralityFlip);
    dstToSrcMatrix = math::computePortalDstToSrc(srcFrame, dstFrame, scaleRatio, chiralityFlip);
    if (localClipPolygon.empty()) {
        localClipPolygon = makeRectClipPolygon(halfExtents);
    }
}

Mat4d Entity::localModelMatrix() const {
    const double s = pose.uniformScale;
    const Mat4d S = math::scaleMatrix(
        s * static_cast<double>(localScale.x),
        s * static_cast<double>(localScale.y),
        s * static_cast<double>(localScale.z)
    );
    return pose.frame * S;
}

void WorldState::clear() {
    cells.clear();
    meshes.clear();
    materials.clear();
    entities.clear();
    portals.clear();
    lights.clear();
}

CellId WorldState::addCell(const std::string& name, double curvatureK) {
    Cell c{};
    c.id = static_cast<CellId>(cells.size());
    c.name = name;
    c.curvatureK = curvatureK;
    cells.push_back(c);
    return c.id;
}

void MeshResource::recomputeBounds() {
    localBounds = data.computeBounds();
    ranges.clear();
    constexpr size_t stride = 12 * 3; // One box per range on a run of stone blocks.
    const size_t count = data.indices.size() / 3 * 3;
    ranges.reserve((count + stride - 1) / stride);
    for (size_t i = 0; i < count; i += stride) {
        const size_t end = std::min(count, i + stride);
        math::AABB bounds;
        for (size_t k = i; k < end; ++k)
            bounds.expand(data.vertices.at(data.indices[k]).position);
        // A ray grazing an edge is admitted with a small barycentric
        // tolerance. Never cull a range more tightly than that test.
        const Vec3f pad = (bounds.max - bounds.min) * 4.e-6f + Vec3f{1.e-6f,1.e-6f,1.e-6f};
        bounds.min = bounds.min - pad;
        bounds.max = bounds.max + pad;
        ranges.push_back({bounds, uint32_t(i), uint32_t(end)});
    }
}

MeshId WorldState::addMesh(const std::string& name, geometry::MeshData meshData) {
    MeshResource res{};
    res.id = static_cast<MeshId>(meshes.size());
    res.name = name;
    // Release spare construction capacity once, not on every animated cut.
    meshData.vertices.shrink_to_fit();
    meshData.indices.shrink_to_fit();
    res.data = std::move(meshData);
    res.recomputeBounds();
    res.generation = ++nextMeshGeneration_;
    meshes.push_back(std::move(res));
    return static_cast<MeshId>(meshes.size() - 1);
}

void WorldState::updateMesh(MeshId id, geometry::MeshData newMeshData) {
    if (id >= meshes.size()) {
        return;
    }
    MeshResource& res = meshes[id];
    res.data = std::move(newMeshData);
    res.recomputeBounds();
    res.generation = ++nextMeshGeneration_;
}

MaterialId WorldState::addMaterial(const Material& mat) {
    Material copy = mat;
    copy.id = static_cast<MaterialId>(materials.size());
    materials.push_back(copy);
    return copy.id;
}

MaterialId WorldState::findMaterialByName(const std::string& name) const {
    for (const Material& m : materials) {
        if (m.name == name) {
            return m.id;
        }
    }
    return INVALID_ID;
}

EntityId WorldState::addEntity(const Entity& entityProto) {
    Entity e = entityProto;
    e.id = static_cast<EntityId>(entities.size());
    entities.push_back(e);
    if (e.pose.cell < cells.size()) {
        cells[e.pose.cell].entities.push_back(e.id);
    }
    return e.id;
}

void WorldState::relocateEntityCell(EntityId entityId, CellId newCell) {
    if (entityId >= entities.size() || newCell >= cells.size()) {
        return;
    }
    Entity& e = entities[entityId];
    const CellId oldCell = e.pose.cell;
    if (oldCell == newCell) {
        return;
    }
    if (oldCell < cells.size()) {
        auto& list = cells[oldCell].entities;
        list.erase(std::remove(list.begin(), list.end(), entityId), list.end());
    }
    e.pose.cell = newCell;
    auto& dstList = cells[newCell].entities;
    if (std::find(dstList.begin(), dstList.end(), entityId) == dstList.end()) {
        dstList.push_back(entityId);
    }
}

PointLight& WorldState::addLight(const PointLight& light) {
    lights.push_back(light);
    return lights.back();
}

PortalId WorldState::addPortalEdge(
    CellId srcCell,
    CellId dstCell,
    const Mat4d& srcFrame,
    const Mat4d& dstFrame,
    const Vec2f& halfExtents,
    const std::vector<Vec3f>& clipPoly,
    double scaleRatio,
    int chiralityFlip,
    bool active
) {
    PortalEdge edge{};
    edge.id = static_cast<PortalId>(portals.size());
    edge.srcCell = srcCell;
    edge.dstCell = dstCell;
    edge.srcFrame = srcFrame;
    edge.dstFrame = dstFrame;
    edge.halfExtents = halfExtents;
    edge.localClipPolygon = clipPoly.empty() ? makeRectClipPolygon(halfExtents) : clipPoly;
    edge.scaleRatio = scaleRatio;
    edge.chiralityFlip = chiralityFlip;
    edge.active = active;
    edge.recomputeMatrices();

    portals.push_back(edge);
    if (srcCell < cells.size()) {
        cells[srcCell].outgoingPortals.push_back(edge.id);
    }
    return edge.id;
}

std::pair<PortalId, PortalId> WorldState::addPortalPair(
    CellId cellA,
    CellId cellB,
    const Mat4d& frameInA,
    const Mat4d& frameInB,
    const Vec2f& halfExtentsA,
    const std::vector<Vec3f>& clipPolyA,
    double scaleRatioAToB,
    int chiralityFlip,
    bool active
) {
    const float s = static_cast<float>((std::abs(scaleRatioAToB) > 1e-9) ? scaleRatioAToB : 1.0);
    const Vec2f halfExtentsB{halfExtentsA.x * s, halfExtentsA.y * s};

    std::vector<Vec3f> clipPolyB;
    if (!clipPolyA.empty()) {
        clipPolyB.reserve(clipPolyA.size());
        // Mirror X if orientation-preserving glue (-X_B = +X_A) so symmetric arch/polygon matches;
        // keep CCW winding in frameInB!
        for (size_t i = 0; i < clipPolyA.size(); ++i) {
            const Vec3f& p = clipPolyA[clipPolyA.size() - 1 - i];
            clipPolyB.push_back({-static_cast<float>(chiralityFlip) * p.x * s, p.y * s, 0.0f});
        }
        // Check signed area in XY and reverse if CW
        float area2 = 0.0f;
        for (size_t i = 0; i < clipPolyB.size(); ++i) {
            const Vec3f& a = clipPolyB[i];
            const Vec3f& b = clipPolyB[(i + 1) % clipPolyB.size()];
            area2 += a.x * b.y - b.x * a.y;
        }
        if (area2 < 0.0f) {
            std::reverse(clipPolyB.begin(), clipPolyB.end());
        }
    }

    const PortalId ab = addPortalEdge(
        cellA, cellB, frameInA, frameInB, halfExtentsA, clipPolyA, scaleRatioAToB, chiralityFlip, active
    );
    const PortalId ba = addPortalEdge(
        cellB, cellA, frameInB, frameInA, halfExtentsB, clipPolyB, 1.0 / scaleRatioAToB, chiralityFlip, active
    );
    portals[ab].twinId = ba;
    portals[ba].twinId = ab;
    return {ab, ba};
}

void WorldState::bakeCellForObjExport(
    CellId cellId,
    geometry::MeshData& outMesh,
    std::vector<io::ObjMaterial>& outMaterials
) const {
    outMesh = {};
    outMaterials.clear();

    for (const Material& m : materials) {
        io::ObjMaterial om{};
        om.name = m.name;
        om.ambient = m.baseColor * 0.20f;
        om.diffuse = m.baseColor;
        om.specular = {m.specularStrength, m.specularStrength, m.specularStrength};
        om.emissive = m.emissiveColor;
        om.shininess = m.shininess;
        om.opacity = 1.0f;
        outMaterials.push_back(om);
    }

    if (cellId >= cells.size()) {
        return;
    }

    for (EntityId eid : cells[cellId].entities) {
        if (eid >= entities.size()) {
            continue;
        }
        const Entity& ent = entities[eid];
        if (!ent.visible || ent.meshId >= meshes.size()) {
            continue;
        }
        const geometry::MeshData& srcMesh = meshes[ent.meshId].data;
        std::string fallbackMatName = "default";
        if (ent.materialId < materials.size()) {
            fallbackMatName = materials[ent.materialId].name;
        }
        geometry::MeshData tagged = srcMesh;
        for (geometry::SubMesh& sm : tagged.subMeshes) {
            if (sm.materialName.empty() || sm.materialName == "default") {
                sm.materialName = fallbackMatName;
            }
            sm.name = ent.name + "_" + sm.name;
        }
        outMesh.append(tagged, ent.localModelMatrix());
    }
}

} // namespace axiom
