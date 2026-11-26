#pragma once

#include "engine/geometry/MeshData.h"

#include <string>
#include <vector>

namespace axiom::io {

struct ObjMaterial {
    std::string name = "default";
    math::Vec3f ambient{0.15f, 0.16f, 0.18f};  // Ka
    math::Vec3f diffuse{0.84f, 0.86f, 0.89f};  // Kd
    math::Vec3f specular{0.20f, 0.22f, 0.25f}; // Ks
    math::Vec3f emissive{0.0f, 0.0f, 0.0f};    // Ke
    float shininess = 32.0f;                   // Ns
    float opacity = 1.0f;                      // d
};

struct ObjSceneData {
    geometry::MeshData mesh;
    std::vector<ObjMaterial> materials;
};

class ObjCodec {
public:
    // Exports `mesh` and `materials` into Wavefront .obj and .mtl text buffers.
    static void exportToStrings(
        const geometry::MeshData& mesh,
        const std::vector<ObjMaterial>& materials,
        const std::string& mtlFileName,
        std::string& outObjText,
        std::string& outMtlText
    );

    // Writes `<objPath>` and companion `<stem>.mtl` in the same directory.
    static bool saveFile(
        const std::string& objPath,
        const geometry::MeshData& mesh,
        const std::vector<ObjMaterial>& materials,
        std::string* outError = nullptr
    );

    // Parses Wavefront .obj and optional .mtl text buffers into `outScene`.
    static bool importFromStrings(
        const std::string& objText,
        const std::string& mtlText,
        ObjSceneData& outScene,
        std::string* outError = nullptr
    );

    // Reads `<objPath>` and any referenced `mtllib` companion file from disk.
    static bool loadFile(
        const std::string& objPath,
        ObjSceneData& outScene,
        std::string* outError = nullptr
    );
};

} // namespace axiom::io
