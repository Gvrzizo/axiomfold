#include "engine/geometry/ArchBuilder.h"
#include "engine/geometry/Primitives.h"
#include "engine/io/ObjCodec.h"
#include "engine/io/Screenshot.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

using namespace axiom;
using axiom::math::Vec3f;

int g_failures = 0;

void checkTrue(const char* name, bool cond) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", name);
        ++g_failures;
    }
}

void checkNear(const char* name, double actual, double expected, double tol = 1e-4) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tol) {
        std::fprintf(stderr, "[FAIL] %s: actual=%.8f expected=%.8f (tol=%.2e)\n", name, actual, expected, tol);
        ++g_failures;
    }
}

void verifyConvexPrimitiveOutwardWinding(const char* label, const geometry::MeshData& mesh) {
    checkTrue(label, !mesh.empty() && (mesh.indices.size() % 3 == 0));
    const math::AABB bounds = mesh.computeBounds();
    checkTrue(label, bounds.valid());

    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const auto& v0 = mesh.vertices[mesh.indices[i + 0]];
        const auto& v1 = mesh.vertices[mesh.indices[i + 1]];
        const auto& v2 = mesh.vertices[mesh.indices[i + 2]];

        const Vec3f p0 = v0.position;
        const Vec3f p1 = v1.position;
        const Vec3f p2 = v2.position;
        const Vec3f triCenter = (p0 + p1 + p2) * (1.0f / 3.0f);
        const Vec3f geoN = (p1 - p0).cross(p2 - p0);
        if (geoN.lengthSq() <= 1e-10f) {
            continue;
        }
        // For origin-centered convex primitives, outward face normal must have positive dot with centroid!
        checkTrue(label, geoN.dot(triCenter) > 0.0f);
        const Vec3f avgVertN = (v0.normal + v1.normal + v2.normal).normalized();
        checkTrue(label, geoN.normalized().dot(avgVertN) > 0.5f);
    }
}

void testAllSixPrimitives() {
    const auto box = geometry::Primitives::makeBox(2.0f, 3.0f, 4.0f, "wall");
    verifyConvexPrimitiveOutwardWinding("Box outward CCW winding", box);
    const auto boxB = box.computeBounds();
    checkNear("Box width", boxB.max.x - boxB.min.x, 2.0);
    checkNear("Box height", boxB.max.y - boxB.min.y, 3.0);
    checkNear("Box depth", boxB.max.z - boxB.min.z, 4.0);

    const auto sphere = geometry::Primitives::makeSphere(1.25f, 24, 16, "sphere");
    verifyConvexPrimitiveOutwardWinding("Sphere outward CCW winding", sphere);
    const auto sphB = sphere.computeBounds();
    checkNear("Sphere diameter Y", sphB.max.y - sphB.min.y, 2.50, 1e-3);

    const auto cyl = geometry::Primitives::makeCylinder(0.8f, 2.2f, 20, "cyl");
    verifyConvexPrimitiveOutwardWinding("Cylinder outward CCW winding", cyl);
    checkNear("Cylinder height", cyl.computeBounds().max.y - cyl.computeBounds().min.y, 2.2);

    const auto cone = geometry::Primitives::makeCone(0.9f, 1.8f, 20, "cone");
    verifyConvexPrimitiveOutwardWinding("Cone outward CCW winding", cone);
    checkNear("Cone height", cone.computeBounds().max.y - cone.computeBounds().min.y, 1.8);

    const auto prism6 = geometry::Primitives::makePrism(6, 1.0f, 2.5f, "prism");
    verifyConvexPrimitiveOutwardWinding("Hexagonal Prism outward CCW winding", prism6);
    checkNear("Prism height", prism6.computeBounds().max.y - prism6.computeBounds().min.y, 2.5);

    const auto frustum8 = geometry::Primitives::makeFrustum(8, 1.2f, 0.6f, 3.0f, "frustum");
    verifyConvexPrimitiveOutwardWinding("Octagonal Frustum outward CCW winding", frustum8);
    checkNear("Frustum height", frustum8.computeBounds().max.y - frustum8.computeBounds().min.y, 3.0);
}

double computeFrontSkinArea(const geometry::MeshData& mesh, float frontZ) {
    double area = 0.0;
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const auto& v0 = mesh.vertices[mesh.indices[i + 0]];
        const auto& v1 = mesh.vertices[mesh.indices[i + 1]];
        const auto& v2 = mesh.vertices[mesh.indices[i + 2]];
        if (v0.normal.z > 0.99f &&
            std::abs(v0.position.z - frontZ) < 1e-4f &&
            std::abs(v1.position.z - frontZ) < 1e-4f &&
            std::abs(v2.position.z - frontZ) < 1e-4f) {
            const Vec3f cross = (v1.position - v0.position).cross(v2.position - v0.position);
            checkTrue("Front wall triangle CCW (+Z)", cross.z > 0.0f);
            area += 0.5 * static_cast<double>(cross.z);
        }
    }
    return area;
}

void testArchBuilderDoorAndWindows() {
    geometry::WallSpec spec{};
    spec.width = 12.0f;
    spec.height = 6.0f;
    spec.thickness = 0.40f;
    spec.wallMaterial = "wall_ivory";
    spec.trimMaterial = "brass_trim";

    // 1 floor-level round-arch doorway (width 2.0, height 3.0 -> rect 2*2 + semicircle 0.5*pi*1^2)
    geometry::WallOpening door{};
    door.name = "center_arch_door";
    door.shape = geometry::OpeningShape::RoundArch;
    door.centerX = 0.0f;
    door.bottomY = 0.0f;
    door.width = 2.0f;
    door.height = 3.0f;
    door.archSegments = 32;
    door.trimWidth = 0.12f;
    door.trimDepth = 0.04f;
    spec.openings.push_back(door);

    // 2 elevated rectangular windows (left and right)
    geometry::WallOpening winL{};
    winL.name = "left_window";
    winL.shape = geometry::OpeningShape::Rect;
    winL.centerX = -3.8f;
    winL.bottomY = 1.4f;
    winL.width = 1.2f;
    winL.height = 1.5f;
    winL.trimWidth = 0.0f;
    spec.openings.push_back(winL);

    geometry::WallOpening winR = winL;
    winR.name = "right_window";
    winR.centerX = +3.8f;
    spec.openings.push_back(winR);

    const auto built = geometry::ArchBuilder::buildWall(spec);
    checkTrue("ArchBuilder emitted 3 portal anchors", built.portalAnchors.size() == 3);

    const double expectedDoorArea = 2.0 * 2.0 + 0.5 * math::kPi * 1.0 * 1.0;
    const double expectedWinArea = 1.2 * 1.5;
    const double expectedWallArea = 12.0 * 6.0 - expectedDoorArea - 2.0 * expectedWinArea;
    const double actualFrontArea = computeFrontSkinArea(built.mesh, 0.20f);
    // Arch polygon has 32 segments so chord area matches analytic semicircle within ~0.003
    checkNear("ArchBuilder multi-opening front skin area conservation", actualFrontArea, expectedWallArea, 0.01);
}

void testObjMtlRoundTripAndAssetImport() {
    geometry::MeshData composite;
    composite.append(geometry::Primitives::makePrism(6, 0.5f, 1.2f, "cyan_mat"), math::Mat4d::identity(), "hex_part", "cyan_mat");
    composite.append(
        geometry::Primitives::makeFrustum(4, 0.8f, 0.4f, 1.5f, "brass_mat"),
        math::translation({2.5, 0.0, -1.0}),
        "obelisk_part",
        "brass_mat"
    );

    std::vector<io::ObjMaterial> mats(2);
    mats[0].name = "cyan_mat";
    mats[0].diffuse = {0.12f, 0.80f, 0.95f};
    mats[0].shininess = 40.0f;
    mats[1].name = "brass_mat";
    mats[1].diffuse = {0.85f, 0.64f, 0.24f};
    mats[1].shininess = 64.0f;

    std::string objText;
    std::string mtlText;
    io::ObjCodec::exportToStrings(composite, mats, "composite.mtl", objText, mtlText);

    io::ObjSceneData reimported;
    std::string err;
    checkTrue("ObjCodec round-trip import succeeds",
              io::ObjCodec::importFromStrings(objText, mtlText, reimported, &err));
    checkTrue("ObjCodec preserves triangle count", reimported.mesh.triangleCount() == composite.triangleCount());
    checkTrue("ObjCodec preserves 2 submeshes", reimported.mesh.subMeshes.size() == 2);
    checkTrue("ObjCodec preserves 2 materials", reimported.materials.size() == 2);
    checkNear("ObjCodec preserves MTL Kd.x", reimported.materials[1].diffuse.x, 0.85, 1e-5);

    const auto origB = composite.computeBounds();
    const auto impB = reimported.mesh.computeBounds();
    checkNear("ObjCodec bounds min.x", impB.min.x, origB.min.x, 1e-4);
    checkNear("ObjCodec bounds max.x", impB.max.x, origB.max.x, 1e-4);
    checkNear("ObjCodec bounds max.y", impB.max.y, origB.max.y, 1e-4);

    // Verify negative relative indices & quad triangulation
    const char* negQuadObj =
        "v -1 0 0\nv 1 0 0\nv 1 2 0\nv -1 2 0\n"
        "f -4 -3 -2 -1\n";
    io::ObjSceneData negScene;
    checkTrue("ObjCodec negative quad face import", io::ObjCodec::importFromStrings(negQuadObj, "", negScene));
    checkTrue("Quad triangulated into 2 triangles", negScene.mesh.triangleCount() == 2);

    // Verify bundled pedestal.obj asset loads cleanly if run from repo root or ctest working dir
    io::ObjSceneData pedestalAsset;
    if (io::ObjCodec::loadFile("../../assets/models/pedestal.obj", pedestalAsset) ||
        io::ObjCodec::loadFile("assets/models/pedestal.obj", pedestalAsset)) {
        checkTrue("Bundled pedestal.obj has 2 materials", pedestalAsset.materials.size() == 2);
        checkTrue("Bundled pedestal.obj has >= 28 triangles", pedestalAsset.mesh.triangleCount() >= 28);
    }
}

void testPngScreenshotEncoder() {
    const int w = 16;
    const int h = 12;
    std::vector<uint8_t> rgba(w * h * 4, 255u);
    // Paint OpenGL bottom row (y=0) bright red and top row (y=h-1) bright green
    for (int x = 0; x < w; ++x) {
        rgba[(0 * w + x) * 4 + 0] = 250;
        rgba[(0 * w + x) * 4 + 1] = 10;
        rgba[(0 * w + x) * 4 + 2] = 20;

        rgba[((h - 1) * w + x) * 4 + 0] = 15;
        rgba[((h - 1) * w + x) * 4 + 1] = 240;
        rgba[((h - 1) * w + x) * 4 + 2] = 30;
    }

    std::vector<uint8_t> png;
    checkTrue("PNG encode succeeds", io::Screenshot::encodePngRgba8(w, h, rgba.data(), /*flipVertically=*/true, png));
    checkTrue("PNG size valid", png.size() > 64);
    checkTrue("PNG magic signature",
              png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' && png[3] == 'G');
    // Check IHDR width=16, height=12 (at bytes 16..23)
    checkTrue("PNG IHDR width == 16", png[19] == 16);
    checkTrue("PNG IHDR height == 12", png[23] == 12);
}

} // namespace

int main() {
    testAllSixPrimitives();
    testArchBuilderDoorAndWindows();
    testObjMtlRoundTripAndAssetImport();
    testPngScreenshotEncoder();

    if (g_failures != 0) {
        std::fprintf(stderr, "Geometry & IO test suite failed with %d error(s).\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("[PASS] All M1 Geometry (6 Primitives + ArchBuilder) & IO (OBJ/MTL + PNG) tests verified.\n");
    return EXIT_SUCCESS;
}
