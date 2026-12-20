#include "engine/geometry/Primitives.h"
#include "engine/render/DrawMesh.h"
#include "engine/spatial/GeodesicRay.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace axiom;
using namespace geometry;

void require(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "Mesh view: %s\n", message);
        std::exit(EXIT_FAILURE);
    }
}

double area(const MeshData &mesh) {
    double sum = 0;
    for (size_t i = 0; i+2 < mesh.indices.size(); i+=3) {
        auto p = [&](size_t k){ return mesh.vertices.at(mesh.indices[i+k]).position.toDouble(); };
        sum += .5 * (p(1)-p(0)).cross(p(2)-p(0)).length();
    }
    return sum;
}

void clip() {
    MeshData m;
    m.append(Primitives::makeBox(2, 2, 2, "blue"));
    m.append(Primitives::makeBox(.5, .5, 1, "gold"), math::translation({0, 2, 0}));
    for (auto &v : m.vertices) {
        v.cavityAO = .5f + .3f * v.position.x;
        v.uv = {v.position.y, .2f * v.position.z};
    }
    const Vec4d cut{.98, -.04, .37, -.025};
    auto front = clipMesh(m, cut), back = clipMesh(m, cut * -1);
    require(std::abs(area(front)+area(back)-area(m)) < 1.e-5, "no double surface or cap at the seam");
    for (const auto &half : {&front, &back}) {
        require(half->subMeshes.size() == 2 && half->subMeshes[0].materialName == "blue" &&
                half->subMeshes[1].materialName == "gold" &&
                half->subMeshes[1].indexOffset == half->subMeshes[0].indexCount &&
                half->subMeshes[1].indexOffset + half->subMeshes[1].indexCount == half->indices.size(),
                "material ranges survive clipping");
        for (const auto &v : half->vertices) {
            const double d = cut.xyz().dot(v.position.toDouble()) + cut.w;
            require(half == &front ? d >= -1e-6 : d <= 1e-6, "correct side of tilted plane");
            require(std::abs(v.cavityAO - .5 - .3*v.position.x) < .00001 &&
                    std::abs(v.uv.x - v.position.y) < .00001 &&
                    std::abs(v.uv.y - .2*v.position.z) < .00001, "cut-edge interpolation");
        }
    }
    require(clipMesh(m,{1,0,0,-1.1}).empty(), "fully clipped mesh");
    m.indices.clear();
    m.indices = {0, 1, 999999};
    m.subMeshes.clear();
    require(clipMesh(m,cut).empty(), "invalid face ignored");
}

void drawing() {
    MeshData m;
    m.append(Primitives::makeBox(2,.15,3));
    m.append(Primitives::makeBox(.05,1,4),math::translation({3,0,0}));
    std::vector<uint32_t> faces;
    auto edges = m.structuralEdges(.80f,.12f,&faces);
    require(faces.size()==6 && edges.size()==8, "exclude the rail and the deck diagonal");
    for (auto i : faces) require(m.vertices[i].normal.y>.99, "only the upward deck");
    require(m.structuralEdges(.80f,3,&faces).empty() && faces.empty(), "clear reusable draft buffers");
    require(m.structuralEdges().size()==48, "full draft still has twelve edges per box");
}

void ranges() {
    // One mesh, widely separated surfaces; also cover reflected and pitched
    // objects. Compare each ray with an unpartitioned copy in triangle order.
    WorldState world;
    world.addCell("quay");
    MeshData stone;
    for (int i = -4; i <= 4; ++i)
        stone.append(Primitives::makeBox(1,1,1), math::translation({2.*i,.1*i,0}));
    Entity e;
    e.meshId = world.addMesh("masonry",stone);
    e.localScale = {-1.22f,.83f,1.52f};
    e.pose.uniformScale = .125;
    e.pose.frame = math::translation({-17,4,5.5}) * math::rotationY(.74) * math::rotationX(-.27);
    world.addEntity(e);
    const auto m = e.localModelMatrix();
    auto &mesh = world.meshes.front();
    auto verify = [&] {
        uint32_t offset = 0;
        for (const auto &range : mesh.ranges) {
            require(range.first == offset && range.end > range.first && range.end % 3 == 0 &&
                    range.end <= mesh.data.indices.size(), "ranges partition full triangles");
            offset = range.end;
            const auto &b = range.bounds;
            for (auto x : {b.min.x,b.max.x}) for (auto y : {b.min.y,b.max.y})
                for (auto z : {b.min.z,b.max.z}) {
                    const auto p = (m * Vec4d{x,y,z,1}).xyz();
                    const Vec3d eps{1e-10,1e-10,1e-10};
                    require(b.overlaps(m,p-eps,p+eps), "affine bounds include all eight corners");
                }
            require(!b.overlaps(m, {0,0,0}, {1,1,1}), "disjoint range");
        }
        require(offset == mesh.data.indices.size() && mesh.ranges.size() > 1, "no missing triangles");
        auto reference = world;
        reference.meshes[0].ranges = {{mesh.localBounds,0,offset}};
        int hits = 0, misses = 0;
        for (int i = -90; i <= 90; ++i) {
            const auto o = (m * Vec4d{.1*i-.45,0,3,1}).xyz();
            const auto dir = (m * Vec4d{.15,0,-1,0}).xyz().normalized();
            const auto hit = spatial::GeodesicRay::cast(world,0,o,dir);
            const auto ref = spatial::GeodesicRay::cast(reference,0,o,dir);
            require(hit.hit == ref.hit && hit.totalDistance == ref.totalDistance &&
                    (hit.hitNormalInHitCell - ref.hitNormalInHitCell).length() < 1e-10,
                    "range culling preserves nearest face and normal");
            hit.hit ? ++hits : ++misses;
        }
        require(hits > 10 && misses > 10, "rays sample both faces and gaps");
    };
    verify();
    const auto first = mesh.generation;
    world.updateMesh(0,clipMesh(stone, {1,.1,.2,-.05}));
    require(mesh.generation != first && mesh.localBounds.min.x > -.3, "updated fragment bounds");
    verify();
    world.updateMesh(0,{});
    require(mesh.ranges.empty() && !mesh.localBounds.valid(), "empty fragment forgets its ranges");
}

void finishes() {
    WorldState w;
    Material m;
    m.gridStrength = 0;
    m.shininess = 36;
    m.name = "blue";
    auto a = w.addMaterial(m);
    m.name = "gold";
    auto b = w.addMaterial(m);
    MeshData mesh;
    mesh.append(Primitives::makeBox(2, 1, 1, "blue"));
    mesh.append(Primitives::makeBox(.5, 1, 1, "gold"), math::translation({1.25,0,0}));
    std::vector<render::DrawVertex> vertices;
    require(render::prepareDrawVertices(w,mesh,vertices), "combine simple finishes");
    require(vertices.size()==mesh.vertices.size() && vertices.front().finish==a && vertices.back().finish==b,
            "the same position on a joint may have two distinct vertices");
    w.materials[b].surveyGlass = true;
    require(!render::prepareDrawVertices(w,mesh,vertices), "glass needs its own pass");
    w.materials[b].surveyGlass = false;
    const auto first = mesh.subMeshes[1].indexOffset;
    mesh.subMeshes[1].indexOffset += 3;
    require(!render::prepareDrawVertices(w,mesh,vertices), "noncontiguous indices");
    mesh.subMeshes[1].indexOffset = first;
    mesh.indices[first] = mesh.indices.front();
    require(!render::prepareDrawVertices(w,mesh,vertices), "a shared vertex cannot change finish");
    mesh.subMeshes[0].materialName = "unknown";
    require(!render::prepareDrawVertices(w,mesh,vertices), "fallback material");
}

void contacts() {
    Entity e;
    e.pose.uniformScale = 2;
    e.pose.frame = math::translation({0,2,0}) * math::rotationY(math::kPi/2);
    const auto beam = Primitives::makeBox(4,.10,1);
    const auto tip = render::ContactShadow::of(e, clipMesh(beam,{1,0,0,0}).computeBounds());
    require(std::abs(tip.foot.y-1.9)<.0001 && std::abs(tip.foot.z+2)<.0001, "rotated half footprint");
    Entity floor;
    const auto bounds = Primitives::makeBox(.50,.25,.50).computeBounds();
    floor.pose.frame = math::translation({0,1.6,-4.1});
    require(tip.reaches(render::ContactShadow::of(floor,bounds)), "receiver near overhang");
    floor.pose.frame = math::translation({0,1.6,3.0});
    require(!tip.reaches(render::ContactShadow::of(floor,bounds)), "no shadow of absent half");
    floor.pose.frame = math::translation({0,2.4,-4.1});
    require(!tip.reaches(render::ContactShadow::of(floor,bounds)), "no shadow on a higher ledge");
}
} // namespace

int main() {
    clip();
    drawing();
    ranges();
    finishes();
    contacts();
}
