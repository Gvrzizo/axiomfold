#include "engine/render/GlesRenderer.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace axiom::render {

namespace {

// Embedded GLSL ES 3.00 fallback (identical to assets/shaders/lit_manifold.{vert,frag})
const char* kFallbackLitVert300 = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in float a_cavityAO;
uniform mat4 u_model;
uniform mat4 u_view;
uniform mat4 u_proj;
uniform mat4 u_normalMat;
uniform float u_curvatureK;
out vec4 v_cellPos;
out vec4 v_viewPos;
out vec3 v_normal;
out vec2 v_uv;
out float v_ao;
vec4 liftPointCK(float K, vec3 p) {
    float r2 = dot(p, p);
    float kr2 = K * r2;
    if (abs(kr2) <= 1e-5) {
        float sc = 1.0 - kr2 / 6.0 + (kr2 * kr2) / 120.0;
        float ck = 1.0 - 0.5 * kr2 + (kr2 * kr2) / 24.0;
        return vec4(p * sc, ck);
    }
    float r = sqrt(r2);
    if (K > 0.0) {
        float sk = sqrt(K);
        return vec4(p * (sin(sk * r) / (sk * r)), cos(sk * r));
    }
    float sk = sqrt(-K);
    return vec4(p * (sinh(sk * r) / (sk * r)), cosh(sk * r));
}
void main() {
    vec4 local4 = (abs(u_curvatureK) > 1e-5) ? liftPointCK(u_curvatureK, a_position) : vec4(a_position, 1.0);
    vec4 cellPos = u_model * local4;
    vec4 viewPos = u_view * cellPos;
    v_cellPos = cellPos;
    v_viewPos = viewPos;
    v_normal = normalize((u_normalMat * vec4(a_normal, 0.0)).xyz);
    v_uv = a_uv;
    v_ao = a_cavityAO;
    gl_Position = u_proj * viewPos;
}
)";

const char* kFallbackLitFrag300 = R"(#version 300 es
precision highp float;
in vec4 v_cellPos;
in vec4 v_viewPos;
in vec3 v_normal;
in vec2 v_uv;
in float v_ao;
uniform vec3 u_baseColor;
uniform vec3 u_gridColor;
uniform vec3 u_emissiveColor;
uniform vec4 u_gridParams;
uniform vec3 u_materialParams;
uniform float u_highlight;
uniform vec3 u_ambientColor;
uniform vec3 u_fogColor;
uniform float u_fogDensity;
uniform float u_curvatureK;
uniform vec3 u_cameraPos;
uniform int u_lightCount;
uniform vec4 u_lightPosRange[4];
uniform vec4 u_lightColorIntens[4];
out vec4 o_color;
float evalGridMask(vec2 metricUv, float spacing, float lineWidth) {
    vec2 scaled = metricUv / max(spacing, 1e-3);
    vec2 deriv = max(fwidth(scaled), vec2(1e-4));
    vec2 distToLine = abs(fract(scaled - 0.5) - 0.5);
    vec2 halfW = vec2(lineWidth * 0.5 / max(spacing, 1e-3));
    vec2 aa = smoothstep(halfW + deriv * 1.25, max(halfW - deriv * 0.5, vec2(0.0)), distToLine);
    return max(aa.x, aa.y);
}
void main() {
    vec2 scaledUv = v_uv * u_gridParams.w;
    float gridFactor = 0.0;
    if (u_gridParams.z > 0.001) {
        float major = evalGridMask(scaledUv, u_gridParams.x, u_gridParams.y);
        float minor = evalGridMask(scaledUv, u_gridParams.x * 0.25, u_gridParams.y * 0.55) * 0.35;
        gridFactor = clamp(max(major, minor) * u_gridParams.z, 0.0, 1.0);
    }
    vec3 albedo = mix(u_baseColor, u_gridColor, gridFactor);
    vec3 litColor = albedo + u_emissiveColor;
    if (u_materialParams.z < 0.5) {
        vec3 N = normalize(v_normal);
        vec3 P = v_cellPos.xyz / max(abs(v_cellPos.w), 1e-5);
        vec3 V = normalize(u_cameraPos - P);
        vec3 totalLight = u_ambientColor * (0.65 + 0.35 * N.y) * v_ao;
        vec3 totalSpec = vec3(0.0);
        for (int i = 0; i < 4; ++i) {
            if (i >= u_lightCount) break;
            vec3 Lvec = u_lightPosRange[i].xyz - P;
            float dist = length(Lvec);
            vec3 L = (dist > 1e-4) ? (Lvec / dist) : vec3(0.0, 1.0, 0.0);
            float normD = clamp(dist / max(u_lightPosRange[i].w, 0.5), 0.0, 1.0);
            float w = (1.0 - normD * normD);
            float atten = (w * w) / (1.0 + 0.09 * dist + 0.032 * dist * dist);
            float ndotl = max(dot(N, L), 0.0);
            vec3 radiance = u_lightColorIntens[i].rgb * (u_lightColorIntens[i].a * atten);
            totalLight += radiance * ndotl;
            if (ndotl > 0.0 && u_materialParams.x > 0.001) {
                vec3 H = normalize(L + V);
                totalSpec += radiance * (pow(max(dot(N, H), 0.0), u_materialParams.y) * u_materialParams.x);
            }
        }
        litColor = albedo * totalLight + totalSpec * v_ao + u_emissiveColor;
        if (u_highlight > 0.001) {
            float rim = pow(1.0 - clamp(abs(dot(N, V)), 0.0, 1.0), 2.2);
            litColor += vec3(0.0, 0.90, 1.0) * (0.22 + 0.68 * rim) * u_highlight;
        }
    }
    float viewDist = length(v_viewPos.xyz / max(abs(v_viewPos.w), 1e-5));
    float fogFactor = clamp(1.0 - exp(-pow(viewDist * u_fogDensity, 1.45)), 0.0, 1.0);
    vec3 finalRgb = mix(litColor, u_fogColor, fogFactor);
    finalRgb = finalRgb / (vec3(1.0) + finalRgb * 0.16);
    o_color = vec4(finalRgb, 1.0);
}
)";

// Lightweight flat/portal/stencil/depth-reset shader (zero discard, zero gl_FragDepth!)
const char* kPortalFlatVert300 = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_position;
uniform mat4 u_mvp;
uniform float u_forceFarDepth;
void main() {
    if (u_forceFarDepth > 0.5) {
        gl_Position = vec4(a_position.xy, 1.0, 1.0);
    } else {
        gl_Position = u_mvp * vec4(a_position, 1.0);
    }
}
)";

const char* kPortalFlatFrag300 = R"(#version 300 es
precision mediump float;
uniform vec4 u_flatColor;
out vec4 o_color;
void main() {
    o_color = u_flatColor;
}
)";

// 2D Orthographic HUD shader (batched colored quads, zero textures, zero discard)
const char* kHudVert300 = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 a_posPx;
layout(location = 1) in vec4 a_color;
uniform vec2 u_viewport;
out vec4 v_color;
void main() {
    vec2 ndc = vec2(
        (a_posPx.x / u_viewport.x) * 2.0 - 1.0,
        1.0 - (a_posPx.y / u_viewport.y) * 2.0
    );
    v_color = a_color;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
)";

const char* kHudFrag300 = R"(#version 300 es
precision mediump float;
in vec4 v_color;
out vec4 o_color;
void main() {
    o_color = v_color;
}
)";

std::string loadTextFileOrEmpty(const std::string& path) {
    if (path.empty()) return "";
    std::ifstream in(path, std::ios::in | std::ios::binary);
    if (!in.is_open()) return "";
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

GLuint compileGlShader(GLenum type, const char* src) {
    const GLuint sh = glCreateShader(type);
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = 0;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[GlesRenderer] Shader compile failed:\n%s\n", log);
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

GLuint linkGlProgram(const char* vertSrc, const char* fragSrc, bool bindLitAttribs, bool bindHudAttribs) {
    const GLuint vs = compileGlShader(GL_VERTEX_SHADER, vertSrc);
    if (!vs) return 0;
    const GLuint fs = compileGlShader(GL_FRAGMENT_SHADER, fragSrc);
    if (!fs) {
        glDeleteShader(vs);
        return 0;
    }

    const GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);

    if (bindLitAttribs) {
        glBindAttribLocation(prog, 0, "a_position");
        glBindAttribLocation(prog, 1, "a_normal");
        glBindAttribLocation(prog, 2, "a_uv");
        glBindAttribLocation(prog, 3, "a_cavityAO");
    } else if (bindHudAttribs) {
        glBindAttribLocation(prog, 0, "a_posPx");
        glBindAttribLocation(prog, 1, "a_color");
    } else {
        glBindAttribLocation(prog, 0, "a_position");
    }

    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[GlesRenderer] Program link failed:\n%s\n", log);
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

// Crisp built-in 5x7 uppercase/ASCII bitmap font (each row is 5-bit mask, bit 4 = left, bit 0 = right).
const std::array<uint8_t, 7>& glyph5x7(char c) {
    if (c >= 'a' && c <= 'z') {
        c = static_cast<char>(c - 'a' + 'A');
    }
    static const std::array<uint8_t, 7> kBlank{0, 0, 0, 0, 0, 0, 0};
    switch (c) {
        case 'A': { static const std::array<uint8_t,7> g{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'B': { static const std::array<uint8_t,7> g{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g; }
        case 'C': { static const std::array<uint8_t,7> g{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g; }
        case 'D': { static const std::array<uint8_t,7> g{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; return g; }
        case 'E': { static const std::array<uint8_t,7> g{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g; }
        case 'F': { static const std::array<uint8_t,7> g{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g; }
        case 'G': { static const std::array<uint8_t,7> g{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; return g; }
        case 'H': { static const std::array<uint8_t,7> g{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g; }
        case 'I': { static const std::array<uint8_t,7> g{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case 'J': { static const std::array<uint8_t,7> g{0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g; }
        case 'K': { static const std::array<uint8_t,7> g{0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g; }
        case 'L': { static const std::array<uint8_t,7> g{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g; }
        case 'M': { static const std::array<uint8_t,7> g{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g; }
        case 'N': { static const std::array<uint8_t,7> g{0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g; }
        case 'O': { static const std::array<uint8_t,7> g{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'P': { static const std::array<uint8_t,7> g{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g; }
        case 'Q': { static const std::array<uint8_t,7> g{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g; }
        case 'R': { static const std::array<uint8_t,7> g{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g; }
        case 'S': { static const std::array<uint8_t,7> g{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g; }
        case 'T': { static const std::array<uint8_t,7> g{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case 'U': { static const std::array<uint8_t,7> g{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g; }
        case 'V': { static const std::array<uint8_t,7> g{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g; }
        case 'W': { static const std::array<uint8_t,7> g{0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g; }
        case 'X': { static const std::array<uint8_t,7> g{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g; }
        case 'Y': { static const std::array<uint8_t,7> g{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g; }
        case 'Z': { static const std::array<uint8_t,7> g{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g; }
        case '0': { static const std::array<uint8_t,7> g{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g; }
        case '1': { static const std::array<uint8_t,7> g{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g; }
        case '2': { static const std::array<uint8_t,7> g{0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g; }
        case '3': { static const std::array<uint8_t,7> g{0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}; return g; }
        case '4': { static const std::array<uint8_t,7> g{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g; }
        case '5': { static const std::array<uint8_t,7> g{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g; }
        case '6': { static const std::array<uint8_t,7> g{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g; }
        case '7': { static const std::array<uint8_t,7> g{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g; }
        case '8': { static const std::array<uint8_t,7> g{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g; }
        case '9': { static const std::array<uint8_t,7> g{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g; }
        case ':': { static const std::array<uint8_t,7> g{0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g; }
        case '.': { static const std::array<uint8_t,7> g{0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g; }
        case ',': { static const std::array<uint8_t,7> g{0x00,0x00,0x00,0x00,0x04,0x04,0x08}; return g; }
        case '-': { static const std::array<uint8_t,7> g{0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g; }
        case '+': { static const std::array<uint8_t,7> g{0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g; }
        case '/': { static const std::array<uint8_t,7> g{0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g; }
        case '|': { static const std::array<uint8_t,7> g{0x04,0x04,0x04,0x04,0x04,0x04,0x04}; return g; }
        case '[': { static const std::array<uint8_t,7> g{0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}; return g; }
        case ']': { static const std::array<uint8_t,7> g{0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}; return g; }
        case '(': { static const std::array<uint8_t,7> g{0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g; }
        case ')': { static const std::array<uint8_t,7> g{0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g; }
        case '=': { static const std::array<uint8_t,7> g{0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g; }
        case '>': { static const std::array<uint8_t,7> g{0x10,0x08,0x04,0x02,0x04,0x08,0x10}; return g; }
        case '<': { static const std::array<uint8_t,7> g{0x02,0x04,0x08,0x10,0x08,0x04,0x02}; return g; }
        case '_': { static const std::array<uint8_t,7> g{0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; return g; }
        case '!': { static const std::array<uint8_t,7> g{0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g; }
        default: return kBlank;
    }
}

} // namespace

struct GpuMeshBuffer {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ibo = 0;
    GLuint wireIbo = 0;
    uint32_t wireIndexCount = 0;
    uint32_t uploadedGeneration = 0;
};

struct GlesRenderer::Impl {
    GLuint litProg = 0;
    GLint locModel = -1;
    GLint locView = -1;
    GLint locProj = -1;
    GLint locNormalMat = -1;
    GLint locCurvK = -1;
    GLint locBaseColor = -1;
    GLint locGridColor = -1;
    GLint locEmissive = -1;
    GLint locGridParams = -1;
    GLint locMatParams = -1;
    GLint locHighlight = -1;
    GLint locAmbient = -1;
    GLint locFogColor = -1;
    GLint locFogDensity = -1;
    GLint locCamPos = -1;
    GLint locLightCount = -1;
    GLint locLightPosRange = -1;
    GLint locLightColorIntens = -1;

    GLuint portalProg = 0;
    GLint locPortalMvp = -1;
    GLint locPortalForceFar = -1;
    GLint locPortalFlatColor = -1;

    GLuint hudProg = 0;
    GLint locHudViewport = -1;

    GLuint dynamicVao = 0;
    GLuint dynamicVbo = 0;
    GLuint ndcQuadVao = 0;
    GLuint ndcQuadVbo = 0;

    std::unordered_map<MeshId, GpuMeshBuffer> meshCache;

    void ensureMeshUploaded(const MeshResource& res, int glMajor) {
        GpuMeshBuffer& gpu = meshCache[res.id];
        if (gpu.uploadedGeneration == res.generation && gpu.vbo != 0) {
            return;
        }
        if (gpu.vbo == 0) {
            if (glMajor >= 3) {
                glGenVertexArrays(1, &gpu.vao);
            }
            glGenBuffers(1, &gpu.vbo);
            glGenBuffers(1, &gpu.ibo);
            glGenBuffers(1, &gpu.wireIbo);
        }

        if (glMajor >= 3 && gpu.vao != 0) {
            glBindVertexArray(gpu.vao);
        }
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(res.data.vertices.size() * sizeof(geometry::Vertex)),
            res.data.vertices.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                              reinterpret_cast<const void*>(offsetof(geometry::Vertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                              reinterpret_cast<const void*>(offsetof(geometry::Vertex, normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                              reinterpret_cast<const void*>(offsetof(geometry::Vertex, uv)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                              reinterpret_cast<const void*>(offsetof(geometry::Vertex, cavityAO)));

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
        glBufferData(
            GL_ELEMENT_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(res.data.indices.size() * sizeof(uint32_t)),
            res.data.indices.data(),
            GL_STATIC_DRAW
        );

        if (glMajor >= 3 && gpu.vao != 0) {
            glBindVertexArray(0);
        }

        // Build wireframe edge index list for Architect inspection mode.
        std::vector<uint32_t> wireIndices;
        wireIndices.reserve(res.data.indices.size() * 2);
        for (size_t i = 0; i + 2 < res.data.indices.size(); i += 3) {
            const uint32_t a = res.data.indices[i + 0];
            const uint32_t b = res.data.indices[i + 1];
            const uint32_t c = res.data.indices[i + 2];
            wireIndices.push_back(a); wireIndices.push_back(b);
            wireIndices.push_back(b); wireIndices.push_back(c);
            wireIndices.push_back(c); wireIndices.push_back(a);
        }
        gpu.wireIndexCount = static_cast<uint32_t>(wireIndices.size());
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.wireIbo);
        glBufferData(
            GL_ELEMENT_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(wireIndices.size() * sizeof(uint32_t)),
            wireIndices.data(),
            GL_STATIC_DRAW
        );
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

        gpu.uploadedGeneration = res.generation;
    }
};

GlesRenderer::GlesRenderer() : impl_(new Impl()) {}

GlesRenderer::~GlesRenderer() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

bool GlesRenderer::init(int glMajorVersion, const std::string& vertShaderPath, const std::string& fragShaderPath) {
    glMajor_ = glMajorVersion;

    const char* rendStr = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const char* verStr = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    stats_.gpuRenderer = rendStr ? rendStr : "Unknown GPU";
    stats_.glVersion = verStr ? verStr : "Unknown GLES";

    std::string litVert = loadTextFileOrEmpty(vertShaderPath);
    std::string litFrag = loadTextFileOrEmpty(fragShaderPath);
    if (litVert.empty()) litVert = kFallbackLitVert300;
    if (litFrag.empty()) litFrag = kFallbackLitFrag300;

    impl_->litProg = linkGlProgram(litVert.c_str(), litFrag.c_str(), true, false);
    if (!impl_->litProg) {
        return false;
    }
    impl_->locModel = glGetUniformLocation(impl_->litProg, "u_model");
    impl_->locView = glGetUniformLocation(impl_->litProg, "u_view");
    impl_->locProj = glGetUniformLocation(impl_->litProg, "u_proj");
    impl_->locNormalMat = glGetUniformLocation(impl_->litProg, "u_normalMat");
    impl_->locCurvK = glGetUniformLocation(impl_->litProg, "u_curvatureK");
    impl_->locBaseColor = glGetUniformLocation(impl_->litProg, "u_baseColor");
    impl_->locGridColor = glGetUniformLocation(impl_->litProg, "u_gridColor");
    impl_->locEmissive = glGetUniformLocation(impl_->litProg, "u_emissiveColor");
    impl_->locGridParams = glGetUniformLocation(impl_->litProg, "u_gridParams");
    impl_->locMatParams = glGetUniformLocation(impl_->litProg, "u_materialParams");
    impl_->locHighlight = glGetUniformLocation(impl_->litProg, "u_highlight");
    impl_->locAmbient = glGetUniformLocation(impl_->litProg, "u_ambientColor");
    impl_->locFogColor = glGetUniformLocation(impl_->litProg, "u_fogColor");
    impl_->locFogDensity = glGetUniformLocation(impl_->litProg, "u_fogDensity");
    impl_->locCamPos = glGetUniformLocation(impl_->litProg, "u_cameraPos");
    impl_->locLightCount = glGetUniformLocation(impl_->litProg, "u_lightCount");
    impl_->locLightPosRange = glGetUniformLocation(impl_->litProg, "u_lightPosRange");
    impl_->locLightColorIntens = glGetUniformLocation(impl_->litProg, "u_lightColorIntens");

    impl_->portalProg = linkGlProgram(kPortalFlatVert300, kPortalFlatFrag300, false, false);
    if (!impl_->portalProg) {
        return false;
    }
    impl_->locPortalMvp = glGetUniformLocation(impl_->portalProg, "u_mvp");
    impl_->locPortalForceFar = glGetUniformLocation(impl_->portalProg, "u_forceFarDepth");
    impl_->locPortalFlatColor = glGetUniformLocation(impl_->portalProg, "u_flatColor");

    impl_->hudProg = linkGlProgram(kHudVert300, kHudFrag300, false, true);
    if (!impl_->hudProg) {
        return false;
    }
    impl_->locHudViewport = glGetUniformLocation(impl_->hudProg, "u_viewport");

    if (glMajor_ >= 3) {
        glGenVertexArrays(1, &impl_->dynamicVao);
        glGenVertexArrays(1, &impl_->ndcQuadVao);
    }
    glGenBuffers(1, &impl_->dynamicVbo);
    glGenBuffers(1, &impl_->ndcQuadVbo);

    // Pre-upload full-NDC quad for on-chip depth reset inside stencil-gated portal scissor!
    const float ndcQuad[18] = {
        -1.0f, -1.0f, 0.0f,
        +1.0f, -1.0f, 0.0f,
        +1.0f, +1.0f, 0.0f,
        -1.0f, -1.0f, 0.0f,
        +1.0f, +1.0f, 0.0f,
        -1.0f, +1.0f, 0.0f,
    };
    if (glMajor_ >= 3) glBindVertexArray(impl_->ndcQuadVao);
    glBindBuffer(GL_ARRAY_BUFFER, impl_->ndcQuadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(ndcQuad), ndcQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    if (glMajor_ >= 3) glBindVertexArray(0);

    return true;
}

void GlesRenderer::shutdown() {
    if (!impl_) return;
    for (auto& kv : impl_->meshCache) {
        GpuMeshBuffer& b = kv.second;
        if (b.vao) glDeleteVertexArrays(1, &b.vao);
        if (b.vbo) glDeleteBuffers(1, &b.vbo);
        if (b.ibo) glDeleteBuffers(1, &b.ibo);
        if (b.wireIbo) glDeleteBuffers(1, &b.wireIbo);
    }
    impl_->meshCache.clear();

    if (impl_->dynamicVao) glDeleteVertexArrays(1, &impl_->dynamicVao);
    if (impl_->dynamicVbo) glDeleteBuffers(1, &impl_->dynamicVbo);
    if (impl_->ndcQuadVao) glDeleteVertexArrays(1, &impl_->ndcQuadVao);
    if (impl_->ndcQuadVbo) glDeleteBuffers(1, &impl_->ndcQuadVbo);
    impl_->dynamicVao = impl_->dynamicVbo = impl_->ndcQuadVao = impl_->ndcQuadVbo = 0;

    if (impl_->litProg) glDeleteProgram(impl_->litProg);
    if (impl_->portalProg) glDeleteProgram(impl_->portalProg);
    if (impl_->hudProg) glDeleteProgram(impl_->hudProg);
    impl_->litProg = impl_->portalProg = impl_->hudProg = 0;
}

void GlesRenderer::renderCellEntities(
    const WorldState& world,
    CellId cellId,
    const Mat4d& view,
    const Mat4d& proj,
    const Vec3d& camPosInCell,
    int parity,
    EntityId ignoreEntityId,
    bool architecturalCutaway
) {
    if (cellId >= world.cells.size()) {
        return;
    }
    const Cell& cell = world.cells[cellId];

    glUseProgram(impl_->litProg);
    const auto viewF = view.toFloatArray();
    const auto projF = proj.toFloatArray();
    glUniformMatrix4fv(impl_->locView, 1, GL_FALSE, viewF.data());
    glUniformMatrix4fv(impl_->locProj, 1, GL_FALSE, projF.data());
    glUniform1f(impl_->locCurvK, static_cast<float>(cell.curvatureK));
    glUniform3f(impl_->locAmbient, cell.ambientColor.x, cell.ambientColor.y, cell.ambientColor.z);
    glUniform3f(impl_->locFogColor, cell.fogColor.x, cell.fogColor.y, cell.fogColor.z);
    glUniform1f(impl_->locFogDensity, cell.fogDensity);
    glUniform3f(impl_->locCamPos,
                static_cast<float>(camPosInCell.x),
                static_cast<float>(camPosInCell.y),
                static_cast<float>(camPosInCell.z));

    // Upload up to 4 point lights belonging to `cellId`.
    float lightPosRange[16]{};
    float lightColorIntens[16]{};
    int count = 0;
    for (const PointLight& l : world.lights) {
        if (l.cell == cellId && count < 4) {
            lightPosRange[count * 4 + 0] = l.position.x;
            lightPosRange[count * 4 + 1] = l.position.y;
            lightPosRange[count * 4 + 2] = l.position.z;
            lightPosRange[count * 4 + 3] = l.range;
            lightColorIntens[count * 4 + 0] = l.color.x;
            lightColorIntens[count * 4 + 1] = l.color.y;
            lightColorIntens[count * 4 + 2] = l.color.z;
            lightColorIntens[count * 4 + 3] = l.intensity;
            ++count;
        }
    }
    glUniform1i(impl_->locLightCount, count);
    if (count > 0) {
        glUniform4fv(impl_->locLightPosRange, count, lightPosRange);
        glUniform4fv(impl_->locLightColorIntens, count, lightColorIntens);
    }

    Material defaultMat{};

    for (EntityId eid : cell.entities) {
        if (eid == ignoreEntityId || eid >= world.entities.size()) {
            continue;
        }
        const Entity& ent = world.entities[eid];
        if (!ent.visible || ent.meshId >= world.meshes.size()) {
            continue;
        }
        if (architecturalCutaway) {
            if (ent.isCeilingShell && camPosInCell.y > 2.2) {
                continue;
            }
            if (ent.isOuterWallShell) {
                const Vec3d wallPos = ent.pose.frame.col(3).xyz();
                const Vec3d inwardNormal = ent.pose.frame.col(2).xyz();
                if ((camPosInCell - wallPos).dot(inwardNormal) < -0.05) {
                    continue;
                }
            }
        }
        const MeshResource& meshRes = world.meshes[ent.meshId];
        if (meshRes.data.empty()) {
            continue;
        }

        impl_->ensureMeshUploaded(meshRes, glMajor_);
        const GpuMeshBuffer& gpu = impl_->meshCache[ent.meshId];

        const int effectiveParity = parity * ent.pose.parity;
        glFrontFace((effectiveParity >= 0) ? GL_CCW : GL_CW);

        const Mat4d model = ent.localModelMatrix();
        const Mat4d normalMat = math::invert4x4(model).transposed();
        const auto modelF = model.toFloatArray();
        const auto normF = normalMat.toFloatArray();
        glUniformMatrix4fv(impl_->locModel, 1, GL_FALSE, modelF.data());
        glUniformMatrix4fv(impl_->locNormalMat, 1, GL_FALSE, normF.data());
        glUniform1f(impl_->locHighlight, ent.castHighlight ? 1.0f : 0.0f);

        if (glMajor_ >= 3 && gpu.vao != 0) {
            glBindVertexArray(gpu.vao);
        } else {
            glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                                  reinterpret_cast<const void*>(offsetof(geometry::Vertex, position)));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                                  reinterpret_cast<const void*>(offsetof(geometry::Vertex, normal)));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                                  reinterpret_cast<const void*>(offsetof(geometry::Vertex, uv)));
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(geometry::Vertex),
                                  reinterpret_cast<const void*>(offsetof(geometry::Vertex, cavityAO)));
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
        }

        const float metricUvScale = static_cast<float>(ent.pose.uniformScale);

        auto bindMaterialUniforms = [&](const Material& mat) {
            glUniform3f(impl_->locBaseColor, mat.baseColor.x, mat.baseColor.y, mat.baseColor.z);
            glUniform3f(impl_->locGridColor, mat.gridColor.x, mat.gridColor.y, mat.gridColor.z);
            glUniform3f(impl_->locEmissive, mat.emissiveColor.x, mat.emissiveColor.y, mat.emissiveColor.z);
            glUniform4f(impl_->locGridParams, mat.gridSpacing, mat.gridLineWidth, mat.gridStrength, metricUvScale);
            glUniform3f(impl_->locMatParams, mat.specularStrength, mat.shininess, mat.unlit ? 1.0f : 0.0f);
        };

        if (meshRes.data.subMeshes.empty()) {
            const Material& mat = (ent.materialId < world.materials.size()) ? world.materials[ent.materialId] : defaultMat;
            bindMaterialUniforms(mat);
            const uint32_t idxCount = static_cast<uint32_t>(meshRes.data.indices.size());
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(idxCount), GL_UNSIGNED_INT, nullptr);
            ++stats_.drawCalls;
            stats_.trianglesSubmitted += idxCount / 3;
        } else {
            for (const geometry::SubMesh& sm : meshRes.data.subMeshes) {
                if (sm.indexCount == 0) continue;
                MaterialId mid = ent.materialId;
                if (!sm.materialName.empty() && sm.materialName != "default") {
                    const MaterialId namedId = world.findMaterialByName(sm.materialName);
                    if (namedId != INVALID_ID) {
                        mid = namedId;
                    }
                }
                const Material& mat = (mid < world.materials.size()) ? world.materials[mid] : defaultMat;
                bindMaterialUniforms(mat);
                glDrawElements(
                    GL_TRIANGLES,
                    static_cast<GLsizei>(sm.indexCount),
                    GL_UNSIGNED_INT,
                    reinterpret_cast<const void*>(static_cast<uintptr_t>(sm.indexOffset * sizeof(uint32_t)))
                );
                ++stats_.drawCalls;
                stats_.trianglesSubmitted += sm.indexCount / 3;
            }
        }

        if (wireframeOverlay_ && gpu.wireIndexCount > 0) {
            glUseProgram(impl_->portalProg);
            const auto mvpF = (proj * view * model).toFloatArray();
            glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, mvpF.data());
            glUniform1f(impl_->locPortalForceFar, 0.0f);
            glUniform4f(impl_->locPortalFlatColor, 0.0f, 0.90f, 1.0f, 1.0f);
            glDepthFunc(GL_LEQUAL);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.wireIbo);
            glDrawElements(GL_LINES, static_cast<GLsizei>(gpu.wireIndexCount), GL_UNSIGNED_INT, nullptr);
            if (glMajor_ >= 3 && gpu.vao != 0) {
                // Rebind triangle IBO onto VAO so VAO state stays consistent!
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
            }
            glDepthFunc(GL_LESS);
            glUseProgram(impl_->litProg);
            ++stats_.drawCalls;
        }
    }

    if (glMajor_ >= 3) {
        glBindVertexArray(0);
    }
}

void GlesRenderer::renderPortalNode(
    const WorldState& world,
    const VisiblePortalNode& node
) {
    if (node.portalId >= world.portals.size()) {
        return;
    }
    const PortalEdge& edge = world.portals[node.portalId];
    if (edge.localClipPolygon.size() < 3) {
        return;
    }

    ++stats_.visiblePortals;

    // Build triangle fan (or extruded -Z Portal Pocket when camera is crossing within 3*nearDist)
    // so OpenGL's near clip plane never clips away the portal stencil mask mid-crossing!
    const size_t polyN = edge.localClipPolygon.size();
    std::vector<Vec3f> portalTris;
    if (node.usePortalPocket) {
        constexpr float kPocketDepth = -0.16f;
        portalTris.reserve((polyN - 2) * 3 + polyN * 6);
        for (size_t i = 1; i + 1 < polyN; ++i) {
            const Vec3f& a = edge.localClipPolygon[0];
            const Vec3f& b = edge.localClipPolygon[i];
            const Vec3f& c = edge.localClipPolygon[i + 1];
            portalTris.push_back({a.x, a.y, kPocketDepth});
            portalTris.push_back({b.x, b.y, kPocketDepth});
            portalTris.push_back({c.x, c.y, kPocketDepth});
        }
        for (size_t i = 0; i < polyN; ++i) {
            const Vec3f& a = edge.localClipPolygon[i];
            const Vec3f& b = edge.localClipPolygon[(i + 1) % polyN];
            const Vec3f a0{a.x, a.y, 0.0f};
            const Vec3f b0{b.x, b.y, 0.0f};
            const Vec3f a1{a.x, a.y, kPocketDepth};
            const Vec3f b1{b.x, b.y, kPocketDepth};
            portalTris.push_back(a0);
            portalTris.push_back(b0);
            portalTris.push_back(b1);
            portalTris.push_back(a0);
            portalTris.push_back(b1);
            portalTris.push_back(a1);
        }
    } else {
        portalTris.reserve((polyN - 2) * 3);
        for (size_t i = 1; i + 1 < polyN; ++i) {
            portalTris.push_back(edge.localClipPolygon[0]);
            portalTris.push_back(edge.localClipPolygon[i]);
            portalTris.push_back(edge.localClipPolygon[i + 1]);
        }
    }

    auto drawPortalPolygon = [&]() {
        if (glMajor_ >= 3) glBindVertexArray(impl_->dynamicVao);
        glBindBuffer(GL_ARRAY_BUFFER, impl_->dynamicVbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(portalTris.size() * sizeof(Vec3f)),
            portalTris.data(),
            GL_STREAM_DRAW
        );
        glEnableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        glDisableVertexAttribArray(2);
        glDisableVertexAttribArray(3);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3f), nullptr);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(portalTris.size()));
        ++stats_.drawCalls;
        stats_.trianglesSubmitted += static_cast<uint32_t>(portalTris.size() / 3);
    };

    const auto parentMvpF = (node.parentProj * node.parentView * node.portalModelInParent).toFloatArray();
    const int parentDepth = node.depth - 1;
    const int childDepth = node.depth;

    glEnable(GL_SCISSOR_TEST);
    glScissor(node.scissorRect.x, node.scissorRect.y, node.scissorRect.w, node.scissorRect.h);

    // Step 1: Increment stencil (parentDepth -> childDepth) where portal opening passes parent depth test.
    glUseProgram(impl_->portalProg);
    glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, parentMvpF.data());
    glUniform1f(impl_->locPortalForceFar, 0.0f);
    glUniform4f(impl_->locPortalFlatColor, 0.0f, 0.0f, 0.0f, 1.0f);

    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glStencilMask(0xFF);
    glStencilFunc(GL_EQUAL, parentDepth, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_INCR);
    drawPortalPolygon();

    // Step 2: Reset tile depth to 1.0 (far plane) & clear background fog color ONLY on childDepth stencil pixels
    // inside scissorRect (PowerVR Red Line 5: zero mid-frame glClear!).
    const Cell& dstCell = world.cells[node.dstCell];
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_ALWAYS);
    glStencilMask(0x00);
    glStencilFunc(GL_EQUAL, childDepth, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    glUniform1f(impl_->locPortalForceFar, 1.0f);
    glUniform4f(impl_->locPortalFlatColor, dstCell.fogColor.x, dstCell.fogColor.y, dstCell.fogColor.z, 1.0f);

    if (glMajor_ >= 3) glBindVertexArray(impl_->ndcQuadVao);
    else {
        glBindBuffer(GL_ARRAY_BUFFER, impl_->ndcQuadVbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    }
    glDrawArrays(GL_TRIANGLES, 0, 6);
    ++stats_.drawCalls;
    stats_.trianglesSubmitted += 2;

    // Step 3: Render destination cell geometry with Lengyel oblique near-plane projection.
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glStencilFunc(GL_EQUAL, childDepth, 0xFF);
    renderCellEntities(world, node.dstCell, node.dstView, node.dstObliqueProj, node.virtualCamPosInDst, node.parity, INVALID_ID);

    // Step 3b: Recursively render child portals (if maxPortalDepth > 1).
    for (const VisiblePortalNode& child : node.children) {
        renderPortalNode(world, child);
        // Restore childDepth scissor after child recursion returns
        glScissor(node.scissorRect.x, node.scissorRect.y, node.scissorRect.w, node.scissorRect.h);
    }

    // Step 4: Restore parent depth on portal opening & decrement stencil (childDepth -> parentDepth).
    glUseProgram(impl_->portalProg);
    glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, parentMvpF.data());
    glUniform1f(impl_->locPortalForceFar, 0.0f);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_ALWAYS);
    glDisable(GL_CULL_FACE);
    glStencilMask(0xFF);
    glStencilFunc(GL_EQUAL, childDepth, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_DECR);
    drawPortalPolygon();

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glStencilMask(0x00);
}

void GlesRenderer::renderHudPass(const HudDrawList& hud, int viewportW, int viewportH) {
    if (hud.rects.empty() && hud.texts.empty()) {
        return;
    }

    struct HudVertex {
        float x, y;
        float r, g, b, a;
    };
    std::vector<HudVertex> verts;
    verts.reserve(hud.rects.size() * 6 + hud.texts.size() * 120);

    auto pushQuadPx = [&](float x, float y, float w, float h, const Vec4f& c) {
        verts.push_back({x, y, c.x, c.y, c.z, c.w});
        verts.push_back({x + w, y, c.x, c.y, c.z, c.w});
        verts.push_back({x + w, y + h, c.x, c.y, c.z, c.w});
        verts.push_back({x, y, c.x, c.y, c.z, c.w});
        verts.push_back({x + w, y + h, c.x, c.y, c.z, c.w});
        verts.push_back({x, y + h, c.x, c.y, c.z, c.w});
    };

    for (const UiRectCmd& rc : hud.rects) {
        pushQuadPx(rc.x, rc.y, rc.w, rc.h, rc.color);
    }

    for (const UiTextCmd& tc : hud.texts) {
        const float s = std::max(tc.scale, 1.0f);
        float penX = tc.x;
        float penY = tc.y;
        for (char ch : tc.text) {
            if (ch == '\n') {
                penX = tc.x;
                penY += 9.0f * s;
                continue;
            }
            if (ch != ' ') {
                const auto& rows = glyph5x7(ch);
                for (int ry = 0; ry < 7; ++ry) {
                    const uint8_t rowMask = rows[static_cast<size_t>(ry)];
                    if (rowMask == 0) continue;
                    int rx = 0;
                    while (rx < 5) {
                        if ((rowMask & (1u << (4 - rx))) == 0) {
                            ++rx;
                            continue;
                        }
                        int run = 1;
                        while (rx + run < 5 && (rowMask & (1u << (4 - (rx + run)))) != 0) {
                            ++run;
                        }
                        pushQuadPx(penX + rx * s, penY + ry * s, run * s, s, tc.color);
                        rx += run;
                    }
                }
            }
            penX += 6.0f * s;
        }
    }

    if (verts.empty()) {
        return;
    }

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(impl_->hudProg);
    glUniform2f(impl_->locHudViewport, static_cast<float>(viewportW), static_cast<float>(viewportH));

    if (glMajor_ >= 3) glBindVertexArray(impl_->dynamicVao);
    glBindBuffer(GL_ARRAY_BUFFER, impl_->dynamicVbo);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(verts.size() * sizeof(HudVertex)),
        verts.data(),
        GL_STREAM_DRAW
    );
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVertex), reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(HudVertex), reinterpret_cast<const void*>(2 * sizeof(float)));

    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));
    glDisableVertexAttribArray(1);
    if (glMajor_ >= 3) glBindVertexArray(0);

    glDisable(GL_BLEND);
    ++stats_.drawCalls;
    stats_.trianglesSubmitted += static_cast<uint32_t>(verts.size() / 3);
}

void GlesRenderer::renderFrame(
    const WorldState& world,
    const CameraRenderParams& camera,
    const HudDrawList& hud,
    EntityId playerAvatarIgnoreId
) {
    stats_.drawCalls = 0;
    stats_.trianglesSubmitted = 0;
    stats_.visiblePortals = 0;

    glViewport(0, 0, camera.viewportWidth, camera.viewportHeight);
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glStencilMask(0xFF);

    Vec3f clearCol{0.06f, 0.07f, 0.09f};
    if (camera.cell < world.cells.size()) {
        clearCol = world.cells[camera.cell].fogColor;
    }
    glClearColor(clearCol.x, clearCol.y, clearCol.z, 1.0f);
    glClearDepthf(1.0f);
    glClearStencil(0);
    // Single full-frame clear for the entire TBDR render pass!
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_STENCIL_TEST);
    glStencilMask(0x00);
    glStencilFunc(GL_EQUAL, 0, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);

    // 1. Render root cell (`stencil == 0`).
    renderCellEntities(
        world,
        camera.cell,
        camera.viewMatrix,
        camera.projMatrix,
        camera.cameraPosInCell,
        camera.parity,
        playerAvatarIgnoreId,
        camera.architecturalCutaway
    );

    // 2. Render visible Stencil Portals in the same default FBO pass.
    const std::vector<VisiblePortalNode> portalTree = PortalPass::collectVisiblePortals(world, camera);
    for (const VisiblePortalNode& rootPortal : portalTree) {
        renderPortalNode(world, rootPortal);
    }

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);

    // 3. Render 2D HUD / crosshair / Architect overlay.
    renderHudPass(hud, camera.viewportWidth, camera.viewportHeight);
}

bool GlesRenderer::captureFramebufferRgba8(int width, int height, std::vector<uint8_t>& outRgbaPixels) const {
    if (width <= 0 || height <= 0) {
        return false;
    }
    outRgbaPixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, outRgbaPixels.data());
    return glGetError() == GL_NO_ERROR;
}

void GlesRenderer::invalidateDepthStencilAttachments() {
    if (glMajor_ >= 3) {
        // Default framebuffer (FBO 0) in OpenGL ES 3.0 uses GL_DEPTH and GL_STENCIL enums.
        const GLenum discardAttachments[2] = {GL_DEPTH, GL_STENCIL};
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, discardAttachments);
    }
}

} // namespace axiom::render
