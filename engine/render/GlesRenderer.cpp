#include "engine/render/GlesRenderer.h"
#include "engine/render/SunShadow.h"
#include "engine/render/DrawMesh.h"
#include "LitShaders.h"
#include "PrintShaders.h"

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

// The same far-depth quad fills the main sky and the stencil-gated portal background.
// Only the linear part of the inverse view transforms directions. Translation and
// the oblique near plane must not shift the horizon.
const char* kSkyVert300 = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_position;
uniform mat4 u_rayBasis;
out vec3 v_ray;
void main() {
    v_ray = mat3(u_rayBasis) * vec3(a_position.xy, 1.0);
    gl_Position = vec4(a_position.xy, 1.0, 1.0);
}
)";

const char* kSkyFrag300 = R"(#version 300 es
precision highp float;
in vec3 v_ray;
uniform vec3 u_horizon;
uniform vec3 u_sunDir;
out vec4 o_color;

// Periodic, angular ridges. Integer frequencies keep both ends of the panorama joined.
float ridge(float u) {
    vec4 crest = abs(fract(u * vec4(5.0, 13.0, 29.0, 83.0) +
                           vec4(0.21, 0.53, 0.86, 0.47)) - 0.5);
    return dot(crest, vec4(0.20, 0.083, 0.031, 0.011));
}

void main() {
    vec3 ray = normalize(v_ray);
    float h = max(ray.y, 0.0);
    vec3 sky = mix(u_horizon, vec3(0.26, 0.54, 0.76), h * (1.85 - 0.85*h));
    float facing = max(dot(ray, u_sunDir), 0.0);
    float glow = facing*facing;
    glow *= glow;
    glow *= glow;
    sky = mix(sky, vec3(1.0, 0.97, 0.87), 0.44*glow + 0.56*smoothstep(0.9993, 0.9997, facing));

    if (ray.y < 0.22) {
        // A continuous bearing on the perimeter of a diamond, without atan at the seam.
        float x = ray.x / max(abs(ray.x) + abs(ray.z), 0.0001);
        float u = (ray.z < 0.0 ? x : 2.0 - x) * 0.25;
        float farLine = 0.027 + ridge(u + 0.062);
        float nearLine = -0.022 + 0.85*ridge(u + 0.279);
        float farMask = smoothstep(-0.002, 0.002, farLine - ray.y);
        float nearMask = smoothstep(-0.0015, 0.0015, nearLine - ray.y);
        float mist = smoothstep(0.0, 0.13, ray.y);
        sky = mix(sky, vec3(0.52, 0.67, 0.78), farMask * mist * 0.52);
        sky = mix(sky, vec3(0.35, 0.52, 0.65), nearMask * mist * 0.58);
        sky = mix(sky, vec3(0.54, 0.71, 0.78), smoothstep(0.0, 0.44, -ray.y));
    }
    o_color = vec4(sky, 1.0);
}
)";

Vec4f interactionTint(const Entity& e) {
    const float s = std::clamp(e.feedbackStrength, 0.0f, 1.0f);
    switch (e.feedback) {
        case InteractionFeedback::Hover:   return {1.00f, 0.88f, 0.48f, 0.53f*s};
        case InteractionFeedback::Held:    return {1.00f, 0.98f, 0.77f, 0.95f*s};
        case InteractionFeedback::Blocked: return {0.98f, 0.41f, 0.12f, 0.78f*s};
        case InteractionFeedback::Release: return {1.00f, 0.79f, 0.32f, 0.66f*s};
        case InteractionFeedback::Lost:    return {0.27f, 0.42f, 0.55f, 0.72f*s};
        case InteractionFeedback::None:    return {0, 0, 0, 0};
    }
    return {0, 0, 0, 0};
}

// The plate projects the same slopes from the actual eye. Its useful field
// is a band around the observer, so overhead cornices and underwater piers
// don't fill the instrument with overlapping lines.
const char* kSurveyVert = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 a_position;
uniform mat4 u_mvp;
uniform mat4 u_model;
uniform vec3 u_eye;
out vec3 v_delta;
void main() {
    vec4 p = vec4(a_position, 1.0);
    gl_Position = u_mvp * p;
    v_delta = (u_model * p).xyz - u_eye;
}
)";

const char* kSurveyFrag = R"(#version 300 es
precision highp float;
in vec3 v_delta;
uniform float u_ink;
out vec4 o_color;
void main() {
    // A polished surface catches the sky at grazing angles. From the
    // measuring position the reflection retreats to the edge of the lens.
    if (u_ink < 0.0) {
        vec3 normal = normalize(cross(dFdx(v_delta), dFdy(v_delta)));
        vec3 ray = normalize(v_delta);
        vec3 r = reflect(ray,normal);
        float rim = 1.0 - min(1.0,abs(dot(ray,normal)));
        float horizon = smoothstep(-0.15,0.31,r.y);
        float band = r.x + 0.53 * r.y - 0.70 * r.z;
        float gleam = 1.0 - smoothstep(0.016,0.033,abs(band));
        gleam += 0.54 * (1.0 - smoothstep(0.003,0.009,abs(band - 0.052)));
        vec3 sky = mix(vec3(0.12,0.52,0.56), vec3(0.79,0.93,1.0),horizon);
        vec3 glass = mix(vec3(0.018,0.079,0.12), sky, rim * (0.65 * rim + 0.25 * gleam));
        o_color = vec4(glass, -u_ink);
        return;
    }
    float focus = (1.0 - smoothstep(12.8, 16.0, length(v_delta))) *
                  (1.0 - smoothstep(0.95, 1.42, abs(v_delta.y)));
    o_color = vec4(mix(vec3(0.30, 0.87, 0.82), vec3(1.0, 0.93, 0.63), u_ink),
                   focus * mix(0.22, 1.0, u_ink));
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
    GLuint surveyIbo = 0;
    uint32_t surveyIndexCount = 0;
    uint32_t surveyFillCount = 0;
    bool surveyReady = false;
    uint32_t wireIndexCount = 0;
    uint32_t structureIndexCount = 0;
    bool structureEdgesReady = false;
    bool hasPalette = false;
    std::vector<math::AABB> partBounds;
    bool allIndicesUsed = false;
    uint32_t uploadedGeneration = 0;
};

struct SunMap {
    GLuint texture = 0;
    uint32_t size = 0;
    Mat4d cellToSun = Mat4d::identity();
    bool fixedProjection = false;
    Vec3d direction{};
    std::vector<SunCaster> casters;
};

// Resources owned only by the optional print path. Use immutable textures so
// the per-pixel fetches always address precisely the current drawable.
struct PrintPass {
    GLuint relief = 0, plate = 0;
    GLuint fbo = 0, normal = 0, depth = 0, tags = 0;
    GLint calm, reliefCalm;
    GLint model, tag, view, lens, seam, secondCenter, secondHalf;
    int width = 0, height = 0;
    GLint vp, time, pigment, rays, eye, clip, clock, style, center, halfSize, sun, light, direction;

    void releaseTarget() {
        if (fbo) glDeleteFramebuffers(1, &fbo);
        if (normal) glDeleteTextures(1, &normal);
        if (depth) glDeleteTextures(1, &depth);
        if (tags) glDeleteTextures(1, &tags);
        fbo = normal = depth = tags = 0;
    }

    void shutdown() {
        releaseTarget();
        if (relief) glDeleteProgram(relief);
        if (plate) glDeleteProgram(plate);
        relief = plate = 0;
    }

    bool prepare(int w, int h) {
        if (!relief) {
            relief = linkGlProgram(kPrintVertex, kPrintFragment, false, false);
            plate = linkGlProgram(kPlateVertex, kPlateFragment, false, false);
            if (!relief || !plate) {
                shutdown();
                return false;
            }
            calm = glGetUniformLocation(plate, "uQuiet");
            reliefCalm = glGetUniformLocation(relief, "uQuiet");
            model = glGetUniformLocation(relief, "uModel");
            tag = glGetUniformLocation(relief, "uView");
            seam = glGetUniformLocation(relief, "uSeam");
            view = glGetUniformLocation(plate, "uView");
            lens = glGetUniformLocation(plate, "uLens");
            vp = glGetUniformLocation(relief, "uVP");
            time = glGetUniformLocation(relief, "uTime");
            pigment = glGetUniformLocation(relief, "uPigment");
            rays = glGetUniformLocation(plate, "uRays");
            eye = glGetUniformLocation(plate, "uEye");
            clip = glGetUniformLocation(plate, "uClip");
            clock = glGetUniformLocation(plate, "uTime");
            style = glGetUniformLocation(plate, "uStyle");
            center = glGetUniformLocation(plate, "uCenter");
            halfSize = glGetUniformLocation(plate, "uHalf");
            secondCenter = glGetUniformLocation(plate, "uSecondCenter");
            secondHalf = glGetUniformLocation(plate, "uSecondHalf");
            sun = glGetUniformLocation(plate, "uDisc");
            light = glGetUniformLocation(plate, "uLight");
            direction = glGetUniformLocation(plate, "uDirection");
            glUseProgram(plate);
            glUniform1i(glGetUniformLocation(plate, "uViews"), 3);
            glUniform1i(glGetUniformLocation(plate, "uNormal"), 0);
            glUniform1i(glGetUniformLocation(plate, "uDepth"), 1);
            glUniform1i(glGetUniformLocation(plate, "uShadow"), 2);
        }
        if (fbo && w == width && h == height) return true;
        releaseTarget();
        width = w;
        height = h;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        auto attach = [&](GLuint& texture, GLenum format, GLenum target) {
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexStorage2D(GL_TEXTURE_2D, 1, format, w, h);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glFramebufferTexture2D(GL_FRAMEBUFFER, target, GL_TEXTURE_2D, texture, 0);
        };
        attach(normal, GL_RGBA8, GL_COLOR_ATTACHMENT0);
        attach(tags, GL_R8, GL_COLOR_ATTACHMENT1);
        attach(depth, GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL_ATTACHMENT);
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2,buffers);
        glBindTexture(GL_TEXTURE_2D, 0);
        const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (!ok) {
            std::fprintf(stderr, "[GlesRenderer] Cannot create print target %dx%d.\n", w, h);
            releaseTarget();
        }
        return ok;
    }
};

struct GlesRenderer::Impl {
    PrintPass print;
    std::unordered_map<CellId, SunMap> sunMaps;
    std::vector<SunCaster> nextCasters;
    GLuint skyProg = 0;
    GLuint surveyProg = 0;
    GLint surveyMvp = -1, surveyModel = -1, surveyEye = -1;
    GLint surveyInk = -1;
    float surveyWidth = 1;
    GLint locSkyBasis = -1;
    GLint locSkyHorizon = -1;
    GLint locSkySun = -1;
    GLint locFeedback = -1;
    GLint locSun = -1;
    GLint locDrawing = -1;
    GLint locFinishes = -1;
    GLint locPalette = -1;
    GLint locContacts = -1, locContactCount = -1;
    GLint locShadowTexel = -1;
    GLint locCellToSun = -1;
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

    std::vector<DrawVertex> drawVertices;
    void ensureMeshUploaded(const WorldState& world, const MeshResource& res, int glMajor,
                            bool wireframe = false, bool structure = false) {
        GpuMeshBuffer& gpu = meshCache[res.id];
        if (gpu.uploadedGeneration == res.generation && gpu.vbo != 0 &&
            (!structure || gpu.structureEdgesReady) && (!wireframe || gpu.wireIndexCount)) {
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
        gpu.hasPalette = prepareDrawVertices(world, res.data, drawVertices);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(drawVertices.size() * sizeof(DrawVertex)),
            drawVertices.data(),
            GL_STATIC_DRAW
        );

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                              reinterpret_cast<const void*>(offsetof(DrawVertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                              reinterpret_cast<const void*>(offsetof(DrawVertex, normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                              reinterpret_cast<const void*>(offsetof(DrawVertex, uv)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                              reinterpret_cast<const void*>(offsetof(DrawVertex, cavityAO)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                              reinterpret_cast<const void*>(offsetof(DrawVertex, finish)));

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

        // A material range can be much smaller than its building, especially through
        // a narrow portal. Compute its local bounds once, alongside the GPU upload.
        gpu.partBounds.assign(res.data.subMeshes.size(), {});
        size_t nextIndex = 0;
        gpu.allIndicesUsed = true;
        for (size_t i = 0; i < res.data.subMeshes.size(); ++i) {
            const auto& part = res.data.subMeshes[i];
            gpu.allIndicesUsed &= part.indexOffset == nextIndex;
            nextIndex = static_cast<size_t>(part.indexOffset) + part.indexCount;
            for (size_t j = part.indexOffset; j < nextIndex && j < res.data.indices.size(); ++j) {
                const auto idx = res.data.indices[j];
                if (idx < res.data.vertices.size()) gpu.partBounds[i].expand(res.data.vertices[idx].position);
            }
        }
        gpu.allIndicesUsed &= nextIndex == res.data.indices.size();

        // No permanent 2x triangle index list in normal play. A request
        // for one type of line work does not also upload the other type.
        gpu.wireIndexCount = gpu.structureIndexCount = 0;
        gpu.structureEdgesReady = structure;
        if (wireframe || structure) {
            std::vector<uint32_t> lines;
            if (wireframe) {
                const auto& ids = res.data.indices;
                lines.reserve(ids.size() * 2);
                for (size_t i = 0; i + 2 < ids.size(); i += 3)
                    lines.insert(lines.end(), {ids[i],ids[i+1],ids[i+1],ids[i+2],ids[i+2],ids[i]});
                gpu.wireIndexCount = lines.size();
            }
            if (structure) {
                const auto folds = res.data.structuralEdges();
                gpu.structureIndexCount = folds.size();
                lines.insert(lines.end(), folds.begin(), folds.end());
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.wireIbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, lines.size() * sizeof(uint32_t), lines.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        }
        gpu.surveyReady = false;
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
    impl_->surveyProg = linkGlProgram(kSurveyVert, kSurveyFrag, false, false);
    if (!impl_->surveyProg) return false;
    impl_->surveyMvp = glGetUniformLocation(impl_->surveyProg, "u_mvp");
    impl_->surveyModel = glGetUniformLocation(impl_->surveyProg, "u_model");
    impl_->surveyEye = glGetUniformLocation(impl_->surveyProg, "u_eye");
    impl_->surveyInk = glGetUniformLocation(impl_->surveyProg, "u_ink");
    GLfloat widths[2]{};
    glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, widths);
    impl_->surveyWidth = std::clamp(2.f, widths[0], widths[1]);
    impl_->locFeedback = glGetUniformLocation(impl_->litProg, "u_feedback");
    impl_->locSun = glGetUniformLocation(impl_->litProg, "u_sun");
    impl_->locDrawing = glGetUniformLocation(impl_->litProg, "u_drawing");
    impl_->locPalette = glGetUniformLocation(impl_->litProg, "u_usePalette");
    impl_->locFinishes = glGetUniformLocation(impl_->litProg, "u_finishes[0]");
    impl_->locContacts = glGetUniformLocation(impl_->litProg, "u_contacts[0]");
    impl_->locContactCount = glGetUniformLocation(impl_->litProg, "u_contactCount");
    impl_->locShadowTexel = glGetUniformLocation(impl_->litProg, "u_shadowTexel");
    impl_->locCellToSun = glGetUniformLocation(impl_->litProg, "u_cellToSun");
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
    impl_->print.shutdown();
    for (auto& kv : impl_->meshCache) {
        GpuMeshBuffer& b = kv.second;
        if (b.vao) glDeleteVertexArrays(1, &b.vao);
        if (b.vbo) glDeleteBuffers(1, &b.vbo);
        if (b.ibo) glDeleteBuffers(1, &b.ibo);
        if (b.wireIbo) glDeleteBuffers(1, &b.wireIbo);
        if (b.surveyIbo) glDeleteBuffers(1, &b.surveyIbo);
    }
    impl_->meshCache.clear();
    for (auto& entry : impl_->sunMaps) glDeleteTextures(1, &entry.second.texture);
    impl_->sunMaps.clear();
    if (impl_->skyProg) glDeleteProgram(impl_->skyProg);
    impl_->skyProg = 0;
    if (impl_->surveyProg) glDeleteProgram(impl_->surveyProg);
    impl_->surveyProg = 0;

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

void GlesRenderer::prepareDaylight(const WorldState& world, const Mat4d* cityProjection) {
    auto wantsMap = [&](const Cell& cell) {
        return cell.daylight && cell.sunShadowSize && glMajor_ >= 3 && std::abs(cell.curvatureK) < 1e-8;
    };
    for (auto it = impl_->sunMaps.begin(); it != impl_->sunMaps.end();) {
        if (it->first >= world.cells.size() || !wantsMap(world.cells[it->first])) {
            glDeleteTextures(1, &it->second.texture);
            it = impl_->sunMaps.erase(it);
        } else {
            ++it;
        }
    }
    for (const auto& cell : world.cells) {
        if (!cell.daylight) continue;
        if (!impl_->skyProg) {
            impl_->skyProg = linkGlProgram(kSkyVert300, kSkyFrag300, false, false);
            if (impl_->skyProg) {
                impl_->locSkyBasis = glGetUniformLocation(impl_->skyProg, "u_rayBasis");
                impl_->locSkyHorizon = glGetUniformLocation(impl_->skyProg, "u_horizon");
                impl_->locSkySun = glGetUniformLocation(impl_->skyProg, "u_sunDir");
            }
        }
        if (!wantsMap(cell)) continue;
        const auto* projection = cell.id==0 ? cityProjection : nullptr;
        auto& map = impl_->sunMaps[cell.id];
        const auto dir = sunDirection(cell);
        const auto size = std::clamp(cell.sunShadowSize, 64u, 2048u);
        collectSunCasters(world, cell, impl_->nextCasters);
        if (map.size == size && (map.direction - dir).lengthSq() < 1e-14 &&
            map.fixedProjection == (projection != nullptr) &&
            (!projection || map.cellToSun.m == projection->m) &&
            map.casters == impl_->nextCasters) continue;

        // Only changes to real casters, light or resolution require a pass.
        // The cache deliberately ignores camera, portal recursion and interaction tint.
        map.casters.swap(impl_->nextCasters);
        map.direction = dir;
        map.size = size;
        if (map.texture) glDeleteTextures(1, &map.texture);
        map.texture = 0;
        if (map.casters.empty()) continue;
        map.fixedProjection = projection != nullptr;
        map.cellToSun = projection ? *projection : fitSunProjection(world, dir, map.casters);
        glGenTextures(1, &map.texture);
        glBindTexture(GL_TEXTURE_2D, map.texture);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT16, size, size);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glBindTexture(GL_TEXTURE_2D, 0);

        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, map.texture, 0);
        const GLenum none = GL_NONE;
        glDrawBuffers(1, &none);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::fprintf(stderr, "[GlesRenderer] No depth target for daylight in cell %u.\n", cell.id);
            glDeleteTextures(1, &map.texture);
            map.texture = 0;
        } else {
            glViewport(0, 0, size, size);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_STENCIL_TEST);
            glDisable(GL_CULL_FACE);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
            glClearDepthf(1.0f);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(projection ? .45f : 2.2f, 2.0f);
            glUseProgram(impl_->portalProg);
            glUniform1f(impl_->locPortalForceFar, 0.0f);
            for (const auto& caster : map.casters) {
                const auto& mesh = world.meshes[caster.mesh];
                impl_->ensureMeshUploaded(world, mesh, glMajor_);
                const auto mvp = (map.cellToSun * caster.model).toFloatArray();
                glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, mvp.data());
                glBindVertexArray(impl_->meshCache[caster.mesh].vao);
                glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.data.indices.size()), GL_UNSIGNED_INT, nullptr);
                ++stats_.drawCalls;
                stats_.trianglesSubmitted += static_cast<uint32_t>(mesh.data.triangleCount());
            }
            glBindVertexArray(0);
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
    }
}

void GlesRenderer::renderBackground(const Cell& cell, const Mat4d& view, const Mat4d& proj) {
    if (cell.daylight && impl_->skyProg) {
        glUseProgram(impl_->skyProg);
        const auto basis = math::invert4x4(view) * math::scaleMatrix(1 / proj(0, 0), 1 / proj(1, 1), -1);
        glUniformMatrix4fv(impl_->locSkyBasis, 1, GL_FALSE, basis.toFloatArray().data());
        glUniform3f(impl_->locSkyHorizon, cell.fogColor.x, cell.fogColor.y, cell.fogColor.z);
        const auto dir = Vec3f::fromDouble(sunDirection(cell));
        glUniform3f(impl_->locSkySun, dir.x, dir.y, dir.z);
    } else {
        glUseProgram(impl_->portalProg);
        glUniform1f(impl_->locPortalForceFar, 1.0f);
        glUniform4f(impl_->locPortalFlatColor, cell.fogColor.x, cell.fogColor.y, cell.fogColor.z, 1.0f);
    }

    if (glMajor_ >= 3) glBindVertexArray(impl_->ndcQuadVao);
    else {
        glBindBuffer(GL_ARRAY_BUFFER, impl_->ndcQuadVbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    }
    glDrawArrays(GL_TRIANGLES, 0, 6);
    ++stats_.drawCalls;
    stats_.trianglesSubmitted += 2;
}

void GlesRenderer::renderCellEntities(
    const WorldState& world,
    CellId cellId,
    const Mat4d& view,
    const Mat4d& proj,
    const Vec3d& camPosInCell,
    int parity,
    EntityId ignoreEntityId,
    bool architecturalCutaway,
    ViewClip clip, int stencilDepth
) {
    if (cellId >= world.cells.size()) {
        return;
    }
    const Cell& cell = world.cells[cellId];
    const Mat4d viewProjection = proj * view;

    glUseProgram(impl_->litProg);
    const auto sun = Vec3f::fromDouble(sunDirection(cell));
    glUniform4f(impl_->locSun, sun.x, sun.y, sun.z, cell.daylight ? 1.0f : 0.0f);
    glUniform1i(impl_->locDrawing, structureDrawing_);
    const auto map = impl_->sunMaps.find(cellId);
    if (map != impl_->sunMaps.end() && map->second.texture) {
        glBindTexture(GL_TEXTURE_2D, map->second.texture);
        glUniformMatrix4fv(impl_->locCellToSun, 1, GL_FALSE, map->second.cellToSun.toFloatArray().data());
        glUniform1f(impl_->locShadowTexel, 1.0f / map->second.size);
    } else {
        glUniform1f(impl_->locShadowTexel, 0.0f);
    }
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
    std::vector<Pane> panes;
    std::array<ContactShadow, 3> shadows;
    size_t shadowCount = 0;
    if (cell.daylight && !structureDrawing_) {
        for (const auto id : cell.entities) {
            const auto& e = world.entities[id];
            if (!e.visible || !e.grabbable || !e.collidable || e.meshId >= world.meshes.size()) continue;
            const auto& bounds = world.meshes[e.meshId].localBounds;
            if (!bounds.valid()) continue;
            shadows[shadowCount++] = ContactShadow::of(e, bounds);
            if (shadowCount == shadows.size()) break;
        }
    }
    int currentCount = 0;
    glUniform1i(impl_->locContactCount, 0);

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

        const Mat4d model = ent.localModelMatrix();
        const Mat4d mvp = viewProjection * model;
        // Lifted CK surfaces are not bounded by the Euclidean transforms of their corners.
        if (cell.curvatureK == 0 && clip.excludes(meshRes.localBounds, mvp)) continue;
        impl_->ensureMeshUploaded(world, meshRes, glMajor_, wireframeOverlay_, structureDrawing_);
        const GpuMeshBuffer& gpu = impl_->meshCache[ent.meshId];

        const int effectiveParity = parity * ent.pose.parity;
        glFrontFace((effectiveParity >= 0) ? GL_CCW : GL_CW);

        const Mat4d normalMat = math::invert4x4(model).transposed();
        const auto modelF = model.toFloatArray();
        const auto normF = normalMat.toFloatArray();
        glUniformMatrix4fv(impl_->locModel, 1, GL_FALSE, modelF.data());
        glUniformMatrix4fv(impl_->locNormalMat, 1, GL_FALSE, normF.data());
        glUniform1f(impl_->locHighlight, ent.castHighlight ? 1.0f : 0.0f);
        if (cell.daylight) {
            const auto tint = interactionTint(ent);
            glUniform4f(impl_->locFeedback, tint.x, tint.y, tint.z, tint.w);
            int count = 0;
            if (shadowCount && !ent.backdrop && !ent.grabbable) {
                const auto receiver = ContactShadow::of(ent, meshRes.localBounds);
                float contacts[24];
                for (size_t i = 0; i < shadowCount; ++i) {
                    const auto& item = shadows[i];
                    if (!item.reaches(receiver)) continue;
                    float* p = contacts + count * 8;
                    p[0] = item.foot.x; p[1] = item.foot.z; p[2] = item.foot.y; p[3] = item.scale;
                    p[4] = item.axis.x; p[5] = item.axis.z; p[6] = item.half.x; p[7] = item.half.z;
                    ++count;
                }
                if (count) glUniform4fv(impl_->locContacts, count * 2, contacts);
            }
            if (count != currentCount) glUniform1i(impl_->locContactCount, currentCount = count);
        }

        if (glMajor_ >= 3 && gpu.vao != 0) {
            glBindVertexArray(gpu.vao);
        } else {
            glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                                  reinterpret_cast<const void*>(offsetof(DrawVertex, position)));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                                  reinterpret_cast<const void*>(offsetof(DrawVertex, normal)));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                                  reinterpret_cast<const void*>(offsetof(DrawVertex, uv)));
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                                  reinterpret_cast<const void*>(offsetof(DrawVertex, cavityAO)));
            glEnableVertexAttribArray(4);
            glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(DrawVertex),
                                  reinterpret_cast<const void*>(offsetof(DrawVertex, finish)));
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
        }

        const float metricUvScale = static_cast<float>(ent.pose.uniformScale);

        auto bindMaterialUniforms = [&](const Material& mat) {
            if (structureDrawing_ && !mat.surveyGlass) {
                glUniform3f(impl_->locBaseColor, 0.74f, 0.76f, 0.70f);
                glUniform3f(impl_->locEmissive, 0.16f, 0.16f, 0.15f);
                glUniform4f(impl_->locGridParams, 1, 0, 0, 1);
                glUniform4f(impl_->locMatParams, 0, 1, 0, mat.horizonRadius);
                return;
            }
            glUniform3f(impl_->locBaseColor, mat.baseColor.x, mat.baseColor.y, mat.baseColor.z);
            glUniform3f(impl_->locGridColor, mat.gridColor.x, mat.gridColor.y, mat.gridColor.z);
            glUniform3f(impl_->locEmissive, mat.emissiveColor.x, mat.emissiveColor.y, mat.emissiveColor.z);
            glUniform4f(impl_->locGridParams, mat.gridSpacing, mat.gridLineWidth, mat.gridStrength, metricUvScale);
            glUniform4f(impl_->locMatParams, mat.specularStrength, mat.shininess, mat.unlit ? 1.0f : 0.0f,
                        mat.horizonRadius);
        };

        if (structureDrawing_) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(1, 1);
        }
        const bool palette = cell.daylight && gpu.hasPalette && !structureDrawing_;
        glUniform1i(impl_->locPalette, palette);
        if (palette) {
            glUniform3f(impl_->locEmissive, 0, 0, 0);
            glUniform4f(impl_->locGridParams, 1, 0, 0, 1);
            glUniform4f(impl_->locMatParams, 0, 36, 0, 0);
            const auto n = static_cast<GLsizei>(meshRes.data.indices.size());
            glDrawElements(GL_TRIANGLES, n, GL_UNSIGNED_INT, nullptr);
            ++stats_.drawCalls;
            stats_.trianglesSubmitted += n / 3;
        } else if ((structureDrawing_ && gpu.allIndicesUsed && !ent.backdrop && !ent.grabbable) ||
            meshRes.data.subMeshes.empty()) {
            const Material& mat = (ent.materialId < world.materials.size()) ? world.materials[ent.materialId] : defaultMat;
            bindMaterialUniforms(mat);
            const uint32_t idxCount = static_cast<uint32_t>(meshRes.data.indices.size());
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(idxCount), GL_UNSIGNED_INT, nullptr);
            ++stats_.drawCalls;
            stats_.trianglesSubmitted += idxCount / 3;
        } else {
            for (size_t i = 0; i < meshRes.data.subMeshes.size(); ++i) {
                const auto& sm = meshRes.data.subMeshes[i];
                if (sm.indexCount == 0 || (cell.curvatureK == 0 && clip.excludes(gpu.partBounds[i], mvp))) continue;
                MaterialId mid = ent.materialId;
                if (!sm.materialName.empty() && sm.materialName != "default") {
                    const MaterialId namedId = world.findMaterialByName(sm.materialName);
                    if (namedId != INVALID_ID) {
                        mid = namedId;
                    }
                }
                const Material& mat = (mid < world.materials.size()) ? world.materials[mid] : defaultMat;
                if (mat.surveyGlass && glMajor_ >= 3 &&
                    (ent.pose.frame.col(3).xyz() - camPosInCell).length() < 6 * ent.pose.uniformScale) {
                    panes.push_back({eid, sm.indexOffset, sm.indexCount});
                    continue;
                }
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

        if (structureDrawing_) glDisable(GL_POLYGON_OFFSET_FILL);
        if ((wireframeOverlay_ && gpu.wireIndexCount) ||
            (structureDrawing_ && !ent.backdrop && gpu.structureIndexCount)) {
            glUseProgram(impl_->portalProg);
            const auto mvpF = mvp.toFloatArray();
            glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, mvpF.data());
            glUniform1f(impl_->locPortalForceFar, 0.0f);
            if (structureDrawing_) glUniform4f(impl_->locPortalFlatColor, 0.17f, 0.24f, 0.31f, 1);
            else glUniform4f(impl_->locPortalFlatColor, 0.0f, 0.90f, 1.0f, 1.0f);
            glDepthFunc(GL_LEQUAL);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.wireIbo);
            const uintptr_t offset = structureDrawing_ ? gpu.wireIndexCount * sizeof(uint32_t) : 0;
            const auto count = structureDrawing_ ? gpu.structureIndexCount : gpu.wireIndexCount;
            glDrawElements(GL_LINES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, reinterpret_cast<const void*>(offset));
            if (glMajor_ >= 3 && gpu.vao != 0) {
                // Rebind triangle IBO onto VAO so VAO state stays consistent!
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
            }
            glDepthFunc(GL_LESS);
            glUseProgram(impl_->litProg);
            ++stats_.drawCalls;
        }
    }

    if (!panes.empty() && glMajor_ >= 3)
        renderSurvey(world, cell, viewProjection, camPosInCell, panes, stencilDepth, clip, parity);
    if (glMajor_ >= 3) {
        glBindVertexArray(0);
    }
}

void GlesRenderer::renderSurvey(const WorldState& world, const Cell& cell, const Mat4d& vp,
                                const Vec3d& camera, const std::vector<Pane>& panes, int depth,
                                ViewClip clip, int parity) {
    // Reuse bit 7 of D24S8 only between two portal operations. Keep a
    // faint impression of the real arcade visible under the projected
    // drawing. The rim and any closer foreground hide both ink and glass.
    auto mark = [&](GLenum operation) {
        const bool paint = operation == GL_REPLACE;
        glColorMask(paint, paint, paint, paint);
        glDepthMask(paint);
        glDepthFunc(GL_LEQUAL);
        glStencilMask(0x80);
        glStencilFunc(GL_EQUAL, depth | 0x80, 0x7f);
        glStencilOp(GL_KEEP, GL_KEEP, operation);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1, -2);
        glUseProgram(impl_->surveyProg);
        glUniform3f(impl_->surveyEye, camera.x, camera.y, camera.z);
        glUniform1f(impl_->surveyInk, structureDrawing_ ? -.85f : -.78f);
        for (const auto& pane : panes) {
            auto& e = world.entities[pane.entity];
            const auto model = e.localModelMatrix();
            glUniformMatrix4fv(impl_->surveyMvp, 1, GL_FALSE, (vp * model).toFloatArray().data());
            glUniformMatrix4fv(impl_->surveyModel, 1, GL_FALSE, model.toFloatArray().data());
            glBindVertexArray(impl_->meshCache.at(e.meshId).vao);
            glFrontFace(parity * e.pose.parity >= 0 ? GL_CCW : GL_CW);
            glDrawElements(GL_TRIANGLES, pane.count, GL_UNSIGNED_INT,
                           reinterpret_cast<const void*>(pane.start * sizeof(uint32_t)));
            ++stats_.drawCalls;
            stats_.trianglesSubmitted += pane.count / 3;
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_FALSE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glStencilMask(0);
        glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    };
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    mark(GL_REPLACE);
    glStencilFunc(GL_EQUAL, depth | 0x80, 0xff);
    glDepthFunc(GL_GREATER);
    glLineWidth(impl_->surveyWidth);
    for (auto id : cell.entities) {
        const auto& e = world.entities[id];
        if (!e.visible || !e.collidable || e.meshId >= world.meshes.size() ||
            std::any_of(panes.begin(), panes.end(), [id](const Pane& p){ return p.entity == id; })) continue;
        const auto& mesh = world.meshes[e.meshId];
        const auto model = e.localModelMatrix();
        const auto mvp = vp * model;
        if (clip.excludes(mesh.localBounds, mvp)) continue;
        const auto centre = mesh.localBounds.center();
        const auto delta = (model * Vec4d{centre.x,centre.y,centre.z,1}).xyz() - camera;
        const auto half = mesh.localBounds.halfExtents();
        if (std::abs(delta.y) > 1.42 + half.y * e.pose.uniformScale * e.localScale.y ||
            delta.length() > 16. + half.length() * e.pose.uniformScale * e.localScale.length()) continue;
        auto it = impl_->meshCache.find(e.meshId);
        if (it == impl_->meshCache.end()) continue;
        auto& gpu = it->second;
        glBindVertexArray(gpu.vao);
        if (!gpu.surveyReady) {
            // Reject slivers such as handrail caps. The rule depends only on
            // geometry, not material, room, route or any solution state.
            std::vector<uint32_t> indices;
            const auto edges = mesh.data.structuralEdges(.80f, .12f, &indices);
            gpu.surveyFillCount = indices.size();
            indices.insert(indices.end(), edges.begin(), edges.end());
            if (!gpu.surveyIbo) glGenBuffers(1, &gpu.surveyIbo);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.surveyIbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(uint32_t), indices.data(), GL_STATIC_DRAW);
            gpu.surveyIndexCount = edges.size();
            gpu.surveyReady = true;
        } else glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.surveyIbo);
        if (gpu.surveyIndexCount) {
            glUniformMatrix4fv(impl_->surveyModel, 1, GL_FALSE, model.toFloatArray().data());
            glUniformMatrix4fv(impl_->surveyMvp, 1, GL_FALSE, mvp.toFloatArray().data());
            glUniform1f(impl_->surveyInk, 0);
            glDrawElements(GL_TRIANGLES, gpu.surveyFillCount, GL_UNSIGNED_INT, nullptr);
            glUniform1f(impl_->surveyInk, 1);
            glDrawElements(GL_LINES, gpu.surveyIndexCount, GL_UNSIGNED_INT,
                           reinterpret_cast<const void*>(gpu.surveyFillCount * sizeof(uint32_t)));
            stats_.surveySegments += gpu.surveyIndexCount / 2;
            stats_.trianglesSubmitted += gpu.surveyFillCount / 3;
            stats_.drawCalls += 2;
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ibo);
    }
    glLineWidth(1);
    glDisable(GL_BLEND);
    mark(GL_ZERO);
    glStencilFunc(GL_EQUAL, depth, 0xff);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

void GlesRenderer::renderPortalNode(
    const WorldState& world,
    const VisiblePortalNode& node,
    const CameraRenderParams& camera, const PrintPortal* print
) {
    if (node.portalId >= world.portals.size()) {
        return;
    }
    const PortalEdge& edge = world.portals[node.portalId];
    if (edge.localClipPolygon.size() < 3) {
        return;
    }

    ++stats_.visiblePortals;

    // The ordinary mask is already a convex fan. Only an opening that
    // intersects the eye's near plane needs the split, depth-clamped mask.
    const auto& mask = node.usePortalPocket ? node.pocketTriangles : edge.localClipPolygon;
    const auto mode = node.usePortalPocket ? GL_TRIANGLES : GL_TRIANGLE_FAN;
    auto drawPortalPolygon = [&](bool upload) {
        if (glMajor_ >= 3) glBindVertexArray(impl_->dynamicVao);
        if (upload || glMajor_ < 3) {
            glBindBuffer(GL_ARRAY_BUFFER, impl_->dynamicVbo);
            glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mask.size() * sizeof(Vec3f)),
                         mask.data(), GL_STREAM_DRAW);
            glEnableVertexAttribArray(0);
            glDisableVertexAttribArray(1);
            glDisableVertexAttribArray(2);
            glDisableVertexAttribArray(3);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3f), nullptr);
        }
        glDrawArrays(mode, 0, static_cast<GLsizei>(mask.size()));
        ++stats_.drawCalls;
        stats_.trianglesSubmitted += static_cast<uint32_t>(node.usePortalPocket ? mask.size() / 3 : mask.size() - 2);
    };

    const auto parentMvpF = (node.usePortalPocket ? Mat4d::identity() :
                             (print ? camera.projMatrix : node.parentProj) * node.parentView * node.portalModelInParent).toFloatArray();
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
    drawPortalPolygon(true);

    // Step 2: Reset tile depth to 1.0 (far plane) & clear background fog color ONLY on childDepth stencil pixels
    // inside scissorRect (PowerVR Red Line 5: zero mid-frame glClear!).
    const Cell& dstCell = world.cells[node.dstCell];
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_ALWAYS);
    glStencilMask(0x00);
    glStencilFunc(GL_EQUAL, childDepth, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
    if (print) {
        (*print)(node);
    } else {
        renderBackground(dstCell, node.dstView, node.dstObliqueProj);

        // Step 3: Render destination cell geometry with Lengyel oblique near-plane projection.
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
        glStencilFunc(GL_EQUAL, childDepth, 0xFF);
        const auto clip = ViewClip::scissor(node.scissorRect, camera.viewportWidth, camera.viewportHeight);
        renderCellEntities(world, node.dstCell, node.dstView, node.dstObliqueProj, node.virtualCamPosInDst,
                           node.parity, INVALID_ID, false, clip, childDepth);

    }

    // Step 3b: Recursively render child portals (if maxPortalDepth > 1).
    for (const VisiblePortalNode& child : node.children) {
        renderPortalNode(world, child, camera, print);
        // Restore childDepth scissor after child recursion returns
        glScissor(node.scissorRect.x, node.scissorRect.y, node.scissorRect.w, node.scissorRect.h);
    }

    // Step 4: Restore parent depth on portal opening & decrement stencil (childDepth -> parentDepth).
    glUseProgram(impl_->portalProg);
    glUniformMatrix4fv(impl_->locPortalMvp, 1, GL_FALSE, parentMvpF.data());
    glUniform1f(impl_->locPortalForceFar, 0.0f);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    // Illustration samples the nearest physical surface after recursion.
    glDepthMask(print ? GL_FALSE : GL_TRUE);
    glDepthFunc(GL_ALWAYS);
    glDisable(GL_CULL_FACE);
    glStencilMask(0xFF);
    glStencilFunc(GL_EQUAL, childDepth, 0xFF);
    glStencilOp(GL_KEEP, GL_KEEP, GL_DECR);
    // Only a nested mask can have reused the dynamic buffer here.
    drawPortalPolygon(!node.children.empty());

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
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
    stats_.surveySegments = 0;

    prepareDaylight(world);
    float finishes[finishLimit * 4]{};
    for (unsigned i = 0; i < std::min<size_t>(world.materials.size(), finishLimit); ++i) {
        const auto& m = world.materials[i];
        finishes[i*4] = m.baseColor.x;
        finishes[i*4+1] = m.baseColor.y;
        finishes[i*4+2] = m.baseColor.z;
        finishes[i*4+3] = m.specularStrength;
    }
    glUseProgram(impl_->litProg);
    glUniform4fv(impl_->locFinishes, finishLimit, finishes);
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

    if (camera.cell < world.cells.size() && world.cells[camera.cell].daylight) {
        glDisable(GL_CULL_FACE);
        glDepthFunc(GL_ALWAYS);
        renderBackground(world.cells[camera.cell], camera.viewMatrix, camera.projMatrix);
        glDepthFunc(GL_LESS);
        glEnable(GL_CULL_FACE);
    }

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
        renderPortalNode(world, rootPortal, camera);
    }

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);

    // 3. Render 2D HUD / crosshair / Architect overlay.
    renderHudPass(hud, camera.viewportWidth, camera.viewportHeight);
}

bool GlesRenderer::renderIllustration(const WorldState& world, const CameraRenderParams& camera,
                                      const Illustration& print) {
    const int w=camera.viewportWidth, h=camera.viewportHeight;
    auto& pass=impl_->print;
    if (glMajor_<3 || camera.cell>=world.cells.size() || print.charts.size()!=world.cells.size() ||
        !pass.prepare(w,h)) return false;
    stats_.drawCalls=stats_.trianglesSubmitted=stats_.visiblePortals=stats_.surveySegments=0;
    prepareDaylight(world,&print.lightProjection);

    // Preserve physical depth across the seam. R8 identifies the chart and
    // virtual eye for each pixel, including sky, after the stencil unwinds.
    struct View {
        CellId cell;
        Mat4d view;
        math::IntRect rect;
    };
    std::vector<View> views;
    glBindFramebuffer(GL_FRAMEBUFFER,pass.fbo);
    glViewport(0,0,w,h);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glStencilMask(0xff);
    glStencilFunc(GL_EQUAL,0,0xff);
    glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
    glDepthFunc(GL_LESS);
    glClearStencil(0);
    glClearDepthf(1.f);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);

    const auto draw=[&](CellId cell, const Mat4d& localView, math::IntRect rect, const PortalEdge* edge) {
        const auto& chart=print.charts[cell];
        const Mat4d view=localView*math::invert4x4(chart.toCity);
        const auto vp=camera.projMatrix*view;
        glUseProgram(pass.relief);
        glUniform1f(pass.time,print.seconds);
        glUniform1i(pass.reliefCalm,print.quiet);
        glUniform1f(pass.tag,float(views.size()));
        views.push_back({cell,view,rect});
        Vec3d n{};
        double offset=0;
        if (edge) {
            const auto frame=chart.toCity*edge->dstFrame;
            n=frame.col(2).xyz();
            offset=-n.dot(frame.col(3).xyz());
            glUniform1f(pass.pigment,-2.f);
            glBindVertexArray(0);
            glDrawArrays(GL_TRIANGLES,0,3);
            ++stats_.drawCalls;
            ++stats_.trianglesSubmitted;
        }
        glDepthFunc(GL_LESS);
        glUniform4f(pass.seam,n.x,n.y,n.z,offset);
        const auto clip=ViewClip::scissor(rect,w,h);
        for(const auto& group:world.cells) {
            const auto& source=print.charts[group.id];
            if(group.id!=cell && !(chart.exterior && source.exterior && chart.city==source.city)) continue;
            for(auto id:group.entities) {
                const auto& e=world.entities[id];
                if(!e.visible || e.meshId>=world.meshes.size()) continue;
                const auto& mesh=world.meshes[e.meshId];
                auto model=source.toCity*e.localModelMatrix();
                const auto mvp=vp*model;
                if((e.castsSunShadow || e.backdrop || e.collidable) && clip.excludes(mesh.localBounds,mvp))
                    continue;
                impl_->ensureMeshUploaded(world,mesh,glMajor_);
                const auto& gpu=impl_->meshCache[e.meshId];
                glUniformMatrix4fv(pass.vp,1,GL_FALSE,mvp.toFloatArray().data());
                glUniformMatrix4fv(pass.model,1,GL_FALSE,model.toFloatArray().data());
                glUniform1f(pass.pigment,gpu.hasPalette ? -1.f : float(e.materialId));
                glBindVertexArray(gpu.vao);
                glDrawElements(GL_TRIANGLES,GLsizei(mesh.data.indices.size()),GL_UNSIGNED_INT,nullptr);
                ++stats_.drawCalls;
                stats_.trianglesSubmitted+=uint32_t(mesh.data.triangleCount());
            }
        }
    };
    draw(camera.cell,camera.viewMatrix,{0,0,w,h},nullptr);
    const PrintPortal child=[&](const VisiblePortalNode& node) {
        draw(node.dstCell,node.dstView,node.scissorRect,&world.portals[node.portalId]);
    };
    for(const auto& node:PortalPass::collectVisiblePortals(world,camera))
        renderPortalNode(world,node,camera,&child);

    // An exterior arch may also be seen across the city (e.g. with its
    // sill vertical). Reproject that same gateway from this walking frame.
    const auto& root=print.charts[camera.cell];
    if(root.exterior) for(const auto& other:world.cells) {
        const auto& chart=print.charts[other.id];
        if(!chart.exposedEntrance || chart.city!=root.city || other.id==camera.cell) continue;
        auto observer=camera;
        observer.cell=other.id;
        observer.viewMatrix=camera.viewMatrix*math::invert4x4(root.toCity)*chart.toCity;
        observer.cameraPosInCell=math::invert4x4(observer.viewMatrix).col(3).xyz();
        for(const auto& node:PortalPass::collectVisiblePortals(world,observer))
            if(!print.charts[node.dstCell].exterior) renderPortalNode(world,node,observer,&child);
    }

    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_SCISSOR_TEST);
    glUseProgram(pass.plate);
    const auto& p=camera.projMatrix;
    glUniform2f(pass.clip,float(camera.nearDist),float(camera.farDist));
    glUniform1f(pass.clock,print.seconds);
    glUniform1i(pass.calm,print.quiet);
    glUniform1i(pass.style,int(print.plate));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,pass.normal);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D,pass.depth);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D,pass.tags);
    glActiveTexture(GL_TEXTURE2);
    int index=0;
    for(const auto& layer:views) {
        const auto& chart=print.charts[layer.cell];
        const auto lightCell=chart.exterior ? chart.city : layer.cell;
        const auto shadow=impl_->sunMaps.find(lightCell);
        if(shadow==impl_->sunMaps.end() || !shadow->second.texture) return false;
        const auto inv=math::invert4x4(layer.view);
        const auto rays=inv*math::scaleMatrix(1/p(0,0),1/p(1,1),-1);
        const auto origin=inv.col(3).xyz();
        const auto sun=sunDirection(world.cells[lightCell]);
        const auto& box=layer.rect;
        glScissor(box.x,box.y,box.w,box.h);
        glUniform1f(pass.view,float(index++));
        glUniform1i(pass.lens,int(chart.lens));
        glUniformMatrix4fv(pass.rays,1,GL_FALSE,rays.toFloatArray().data());
        glUniformMatrix4fv(pass.light,1,GL_FALSE,shadow->second.cellToSun.toFloatArray().data());
        glUniform3f(pass.direction,sun.x,sun.y,sun.z);
        glUniform3f(pass.eye,origin.x,origin.y,origin.z);
        glUniform3f(pass.center,chart.center.x,chart.center.y,chart.center.z);
        glUniform2f(pass.halfSize,chart.half.x,chart.half.y);
        glUniform3f(pass.secondCenter,chart.secondCenter.x,chart.secondCenter.y,chart.secondCenter.z);
        glUniform2f(pass.secondHalf,chart.secondHalf.x,chart.secondHalf.y);
        glUniform4f(pass.sun,chart.solarSlope.x,chart.solarSlope.y,chart.solarRadius,chart.silhouetteZ);
        glBindTexture(GL_TEXTURE_2D,shadow->second.texture);
        glDrawArrays(GL_TRIANGLES,0,3);
        ++stats_.drawCalls;
        ++stats_.trianglesSubmitted;
    }
    glDisable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    return true;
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
