#include "engine/io/ObjCodec.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace axiom::io {

namespace {

std::string trimLine(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return s.substr(start, end - start);
}

std::string sanitizeToken(const std::string& raw, const char* fallback) {
    if (raw.empty()) {
        return fallback;
    }
    std::string out = raw;
    for (char& ch : out) {
        if (ch == ' ' || ch == '\t' || ch == '/' || ch == '\\') {
            ch = '_';
        }
    }
    return out;
}

std::string parentDirectory(const std::string& filePath) {
    const size_t slash = filePath.find_last_of("/\\");
    return (slash == std::string::npos) ? "" : filePath.substr(0, slash + 1);
}

std::string replaceExtensionWithMtl(const std::string& objPath, std::string& outMtlBasename) {
    const size_t slash = objPath.find_last_of("/\\");
    const size_t dot = objPath.find_last_of('.');
    std::string mtlPath;
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        mtlPath = objPath.substr(0, dot) + ".mtl";
    } else {
        mtlPath = objPath + ".mtl";
    }
    const size_t mtlSlash = mtlPath.find_last_of("/\\");
    outMtlBasename = (mtlSlash == std::string::npos) ? mtlPath : mtlPath.substr(mtlSlash + 1);
    return mtlPath;
}

bool readWholeFile(const std::string& path, std::string& outContents) {
    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    outContents = ss.str();
    return true;
}

bool writeWholeFile(const std::string& path, const std::string& contents) {
    std::ofstream out(path, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    return out.good();
}

int resolveObjIndex(int rawIdx, size_t count) {
    if (rawIdx > 0) {
        const int idx0 = rawIdx - 1;
        return (static_cast<size_t>(idx0) < count) ? idx0 : -1;
    }
    if (rawIdx < 0) {
        const int idx0 = static_cast<int>(count) + rawIdx;
        return (idx0 >= 0 && static_cast<size_t>(idx0) < count) ? idx0 : -1;
    }
    return -1;
}

struct FaceCorner {
    int v = -1;
    int vt = -1;
    int vn = -1;

    bool operator==(const FaceCorner& o) const {
        return v == o.v && vt == o.vt && vn == o.vn;
    }
};

struct FaceCornerHash {
    size_t operator()(const FaceCorner& fc) const noexcept {
        size_t h = static_cast<size_t>(fc.v + 1) * 73856093u;
        h ^= static_cast<size_t>(fc.vt + 1) * 19349663u;
        h ^= static_cast<size_t>(fc.vn + 1) * 83492791u;
        return h;
    }
};

bool parseFaceCorner(
    const std::string& token,
    size_t posCount,
    size_t uvCount,
    size_t normCount,
    FaceCorner& outCorner
) {
    outCorner = {};
    const size_t s1 = token.find('/');
    if (s1 == std::string::npos) {
        outCorner.v = resolveObjIndex(std::atoi(token.c_str()), posCount);
        return outCorner.v >= 0;
    }

    const std::string vStr = token.substr(0, s1);
    outCorner.v = resolveObjIndex(std::atoi(vStr.c_str()), posCount);
    if (outCorner.v < 0) {
        return false;
    }

    const size_t s2 = token.find('/', s1 + 1);
    if (s2 == std::string::npos) {
        const std::string vtStr = token.substr(s1 + 1);
        if (!vtStr.empty()) {
            outCorner.vt = resolveObjIndex(std::atoi(vtStr.c_str()), uvCount);
        }
        return true;
    }

    const std::string vtStr = token.substr(s1 + 1, s2 - (s1 + 1));
    const std::string vnStr = token.substr(s2 + 1);
    if (!vtStr.empty()) {
        outCorner.vt = resolveObjIndex(std::atoi(vtStr.c_str()), uvCount);
    }
    if (!vnStr.empty()) {
        outCorner.vn = resolveObjIndex(std::atoi(vnStr.c_str()), normCount);
    }
    return true;
}

void parseMtlString(const std::string& mtlText, std::vector<ObjMaterial>& outMaterials) {
    std::istringstream stream(mtlText);
    std::string rawLine;
    ObjMaterial* current = nullptr;

    while (std::getline(stream, rawLine)) {
        const size_t hash = rawLine.find('#');
        const std::string line = trimLine((hash == std::string::npos) ? rawLine : rawLine.substr(0, hash));
        if (line.empty()) {
            continue;
        }
        std::istringstream ls(line);
        std::string cmd;
        ls >> cmd;
        if (cmd == "newmtl") {
            std::string name;
            ls >> name;
            outMaterials.push_back(ObjMaterial{});
            current = &outMaterials.back();
            current->name = sanitizeToken(name, "default");
        } else if (current) {
            if (cmd == "Ka") {
                ls >> current->ambient.x >> current->ambient.y >> current->ambient.z;
            } else if (cmd == "Kd") {
                ls >> current->diffuse.x >> current->diffuse.y >> current->diffuse.z;
            } else if (cmd == "Ks") {
                ls >> current->specular.x >> current->specular.y >> current->specular.z;
            } else if (cmd == "Ke") {
                ls >> current->emissive.x >> current->emissive.y >> current->emissive.z;
            } else if (cmd == "Ns") {
                ls >> current->shininess;
            } else if (cmd == "d") {
                ls >> current->opacity;
            } else if (cmd == "Tr") {
                float tr = 0.0f;
                ls >> tr;
                current->opacity = 1.0f - tr;
            }
        }
    }
}

} // namespace

void ObjCodec::exportToStrings(
    const geometry::MeshData& mesh,
    const std::vector<ObjMaterial>& materials,
    const std::string& mtlFileName,
    std::string& outObjText,
    std::string& outMtlText
) {
    char buf[256];

    // 1. Format MTL file
    std::ostringstream mtl;
    mtl << "# AXIOM // FOLD Self-Contained Wavefront MTL Export\n";
    std::vector<ObjMaterial> matsToWrite = materials;
    if (matsToWrite.empty()) {
        matsToWrite.push_back(ObjMaterial{});
    }
    for (const ObjMaterial& m : matsToWrite) {
        mtl << "\nnewmtl " << sanitizeToken(m.name, "default") << "\n";
        std::snprintf(buf, sizeof(buf), "Ka %.6f %.6f %.6f\n", m.ambient.x, m.ambient.y, m.ambient.z);
        mtl << buf;
        std::snprintf(buf, sizeof(buf), "Kd %.6f %.6f %.6f\n", m.diffuse.x, m.diffuse.y, m.diffuse.z);
        mtl << buf;
        std::snprintf(buf, sizeof(buf), "Ks %.6f %.6f %.6f\n", m.specular.x, m.specular.y, m.specular.z);
        mtl << buf;
        std::snprintf(buf, sizeof(buf), "Ke %.6f %.6f %.6f\n", m.emissive.x, m.emissive.y, m.emissive.z);
        mtl << buf;
        std::snprintf(buf, sizeof(buf), "Ns %.4f\nd %.4f\nillum 2\n", m.shininess, m.opacity);
        mtl << buf;
    }
    outMtlText = mtl.str();

    // 2. Format OBJ file
    std::ostringstream obj;
    obj << "# AXIOM // FOLD Self-Contained Wavefront OBJ Export\n";
    if (!mtlFileName.empty()) {
        obj << "mtllib " << mtlFileName << "\n";
    }
    obj << "\n";

    for (const geometry::Vertex& v : mesh.vertices) {
        std::snprintf(buf, sizeof(buf), "v %.6f %.6f %.6f\n", v.position.x, v.position.y, v.position.z);
        obj << buf;
    }
    for (const geometry::Vertex& v : mesh.vertices) {
        std::snprintf(buf, sizeof(buf), "vt %.6f %.6f\n", v.uv.x, v.uv.y);
        obj << buf;
    }
    for (const geometry::Vertex& v : mesh.vertices) {
        std::snprintf(buf, sizeof(buf), "vn %.6f %.6f %.6f\n", v.normal.x, v.normal.y, v.normal.z);
        obj << buf;
    }

    std::vector<geometry::SubMesh> groups = mesh.subMeshes;
    if (groups.empty() && !mesh.indices.empty()) {
        geometry::SubMesh fallback{};
        fallback.name = "mesh";
        fallback.materialName = matsToWrite[0].name;
        fallback.indexOffset = 0;
        fallback.indexCount = static_cast<uint32_t>(mesh.indices.size());
        groups.push_back(fallback);
    }

    for (const geometry::SubMesh& sm : groups) {
        if (sm.indexCount < 3) {
            continue;
        }
        obj << "\no " << sanitizeToken(sm.name, "group") << "\n";
        obj << "usemtl " << sanitizeToken(sm.materialName, "default") << "\n";

        const size_t end = std::min(static_cast<size_t>(sm.indexOffset + sm.indexCount), mesh.indices.size());
        for (size_t i = sm.indexOffset; i + 2 < end; i += 3) {
            const uint32_t i0 = mesh.indices[i + 0] + 1;
            const uint32_t i1 = mesh.indices[i + 1] + 1;
            const uint32_t i2 = mesh.indices[i + 2] + 1;
            std::snprintf(
                buf,
                sizeof(buf),
                "f %u/%u/%u %u/%u/%u %u/%u/%u\n",
                i0, i0, i0,
                i1, i1, i1,
                i2, i2, i2
            );
            obj << buf;
        }
    }

    outObjText = obj.str();
}

bool ObjCodec::saveFile(
    const std::string& objPath,
    const geometry::MeshData& mesh,
    const std::vector<ObjMaterial>& materials,
    std::string* outError
) {
    std::string mtlBasename;
    const std::string mtlPath = replaceExtensionWithMtl(objPath, mtlBasename);

    std::string objText;
    std::string mtlText;
    exportToStrings(mesh, materials, mtlBasename, objText, mtlText);

    if (!writeWholeFile(mtlPath, mtlText)) {
        if (outError) *outError = "Failed to write MTL file: " + mtlPath;
        return false;
    }
    if (!writeWholeFile(objPath, objText)) {
        if (outError) *outError = "Failed to write OBJ file: " + objPath;
        return false;
    }
    return true;
}

bool ObjCodec::importFromStrings(
    const std::string& objText,
    const std::string& mtlText,
    ObjSceneData& outScene,
    std::string* outError
) {
    outScene = {};
    if (!mtlText.empty()) {
        parseMtlString(mtlText, outScene.materials);
    }

    std::vector<math::Vec3f> positions;
    std::vector<math::Vec2f> uvs;
    std::vector<math::Vec3f> normals;

    std::string currentGroup = "default";
    std::string currentMaterial = "default";
    bool anyMissingNormal = false;

    std::unordered_map<FaceCorner, uint32_t, FaceCornerHash> vertexDedup;

    auto flushOrSelectSubMesh = [&]() -> geometry::SubMesh& {
        auto& sms = outScene.mesh.subMeshes;
        if (!sms.empty() && sms.back().name == currentGroup && sms.back().materialName == currentMaterial) {
            return sms.back();
        }
        if (!sms.empty() && sms.back().indexCount == 0) {
            sms.back().name = currentGroup;
            sms.back().materialName = currentMaterial;
            return sms.back();
        }
        geometry::SubMesh sm{};
        sm.name = currentGroup;
        sm.materialName = currentMaterial;
        sm.indexOffset = static_cast<uint32_t>(outScene.mesh.indices.size());
        sm.indexCount = 0;
        sms.push_back(sm);
        return sms.back();
    };

    std::istringstream stream(objText);
    std::string rawLine;
    int lineNum = 0;

    while (std::getline(stream, rawLine)) {
        ++lineNum;
        const size_t hash = rawLine.find('#');
        const std::string line = trimLine((hash == std::string::npos) ? rawLine : rawLine.substr(0, hash));
        if (line.empty()) {
            continue;
        }

        std::istringstream ls(line);
        std::string cmd;
        ls >> cmd;

        if (cmd == "v") {
            math::Vec3f p{};
            ls >> p.x >> p.y >> p.z;
            positions.push_back(p);
        } else if (cmd == "vt") {
            math::Vec2f uv{};
            ls >> uv.x >> uv.y;
            uvs.push_back(uv);
        } else if (cmd == "vn") {
            math::Vec3f n{};
            ls >> n.x >> n.y >> n.z;
            normals.push_back(n.normalized());
        } else if (cmd == "o" || cmd == "g") {
            std::string name;
            ls >> name;
            currentGroup = sanitizeToken(name, "group");
            vertexDedup.clear();
        } else if (cmd == "usemtl") {
            std::string mat;
            ls >> mat;
            currentMaterial = sanitizeToken(mat, "default");
            vertexDedup.clear();
        } else if (cmd == "f") {
            std::vector<FaceCorner> poly;
            std::string tok;
            while (ls >> tok) {
                FaceCorner fc{};
                if (!parseFaceCorner(tok, positions.size(), uvs.size(), normals.size(), fc)) {
                    if (outError) {
                        *outError = "Invalid face vertex index on line " + std::to_string(lineNum);
                    }
                    return false;
                }
                poly.push_back(fc);
            }
            if (poly.size() < 3) {
                continue;
            }

            geometry::SubMesh& sm = flushOrSelectSubMesh();
            std::vector<uint32_t> polyVerts(poly.size());
            for (size_t k = 0; k < poly.size(); ++k) {
                const FaceCorner& fc = poly[k];
                // When vn is omitted, avoid merging across faces so flat polygons keep crisp normals if needed
                if (fc.vn >= 0) {
                    auto it = vertexDedup.find(fc);
                    if (it != vertexDedup.end()) {
                        polyVerts[k] = it->second;
                        continue;
                    }
                }
                geometry::Vertex vert{};
                vert.position = positions[static_cast<size_t>(fc.v)];
                if (fc.vt >= 0) {
                    vert.uv = uvs[static_cast<size_t>(fc.vt)];
                }
                if (fc.vn >= 0) {
                    vert.normal = normals[static_cast<size_t>(fc.vn)];
                } else {
                    anyMissingNormal = true;
                }
                vert.cavityAO = 0.94f;
                const uint32_t newIdx = static_cast<uint32_t>(outScene.mesh.vertices.size());
                outScene.mesh.vertices.push_back(vert);
                if (fc.vn >= 0) {
                    vertexDedup.emplace(fc, newIdx);
                }
                polyVerts[k] = newIdx;
            }

            // Triangulate N-gon face (v0, vk, vk+1).
            for (size_t k = 1; k + 1 < polyVerts.size(); ++k) {
                const uint32_t i0 = polyVerts[0];
                const uint32_t i1 = polyVerts[k];
                const uint32_t i2 = polyVerts[k + 1];
                if (poly[0].vn < 0 || poly[k].vn < 0 || poly[k + 1].vn < 0) {
                    const math::Vec3f fn = (outScene.mesh.vertices[i1].position - outScene.mesh.vertices[i0].position)
                                               .cross(outScene.mesh.vertices[i2].position - outScene.mesh.vertices[i0].position)
                                               .normalized();
                    if (poly[0].vn < 0) outScene.mesh.vertices[i0].normal = fn;
                    if (poly[k].vn < 0) outScene.mesh.vertices[i1].normal = fn;
                    if (poly[k + 1].vn < 0) outScene.mesh.vertices[i2].normal = fn;
                }
                outScene.mesh.indices.push_back(i0);
                outScene.mesh.indices.push_back(i1);
                outScene.mesh.indices.push_back(i2);
                sm.indexCount += 3;
            }
        }
    }

    (void)anyMissingNormal;
    if (outScene.mesh.empty()) {
        if (outError) {
            *outError = "OBJ input contained no valid triangles";
        }
        return false;
    }

    outScene.mesh.recomputeTangents();
    return true;
}

bool ObjCodec::loadFile(
    const std::string& objPath,
    ObjSceneData& outScene,
    std::string* outError
) {
    std::string objText;
    if (!readWholeFile(objPath, objText)) {
        if (outError) *outError = "Failed to open OBJ file: " + objPath;
        return false;
    }

    // Scan for `mtllib` directive to load companion MTL if present.
    std::string mtlText;
    const std::string dir = parentDirectory(objPath);
    std::istringstream scan(objText);
    std::string rawLine;
    while (std::getline(scan, rawLine)) {
        const size_t hash = rawLine.find('#');
        const std::string line = trimLine((hash == std::string::npos) ? rawLine : rawLine.substr(0, hash));
        if (line.rfind("mtllib ", 0) == 0) {
            const std::string mtlRel = trimLine(line.substr(7));
            if (!mtlRel.empty()) {
                std::string singleMtl;
                if (readWholeFile(dir + mtlRel, singleMtl)) {
                    mtlText += singleMtl + "\n";
                }
            }
        }
    }

    return importFromStrings(objText, mtlText, outScene, outError);
}

} // namespace axiom::io
