#include "engine/platform/Platform.h"

#include <SDL.h>
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace axiom::platform {

struct Platform::Impl {
    SDL_Window* window = nullptr;
    SDL_GLContext glCtx = nullptr;
    SDL_GameController* controller = nullptr;
    Uint64 perfFreq = 1;
    Uint64 startCounter = 0;
    bool prevGrabDown = false;
    bool prevSecondaryDown = false;
    bool prevJumpDown = false;
    bool prevComboMode = false;
    bool prevComboShot = false;
    bool prevComboReset = false;
    bool prevComboUndo = false;
    bool prevComboNext = false;
    bool prevComboPrev = false;
};

namespace {

bool fileExists(const std::string& p) {
    struct stat st {};
    return ::stat(p.c_str(), &st) == 0;
}

float applyDeadzone(Sint16 rawAxis, float deadzone = 0.15f) {
    const float norm = std::clamp(static_cast<float>(rawAxis) / 32767.0f, -1.0f, 1.0f);
    if (std::abs(norm) < deadzone) {
        return 0.0f;
    }
    const float sign = (norm > 0.0f) ? 1.0f : -1.0f;
    return sign * (std::abs(norm) - deadzone) / (1.0f - deadzone);
}

} // namespace

Platform::Platform() : impl_(new Impl()) {}

Platform::~Platform() {
    shutdown();
    delete impl_;
    impl_ = nullptr;
}

bool Platform::init(const PlatformConfig& config) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "[Platform] SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    impl_->perfFreq = SDL_GetPerformanceFrequency();
    impl_->startCounter = SDL_GetPerformanceCounter();

    char* sdlBase = SDL_GetBasePath();
    if (sdlBase) {
        basePath_ = sdlBase;
        SDL_free(sdlBase);
    } else {
        basePath_ = "./";
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    Uint32 winFlags = SDL_WINDOW_OPENGL;
    winFlags |= config.hiddenWindow ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN;

    impl_->window = SDL_CreateWindow(
        config.title.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        config.width,
        config.height,
        winFlags
    );
    if (!impl_->window) {
        std::fprintf(stderr, "[Platform] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return false;
    }

    impl_->glCtx = SDL_GL_CreateContext(impl_->window);
    if (!impl_->glCtx) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        impl_->glCtx = SDL_GL_CreateContext(impl_->window);
    }
    if (!impl_->glCtx) {
        std::fprintf(stderr, "[Platform] SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_Quit();
        return false;
    }

    SDL_GL_SetSwapInterval(config.vsync ? 1 : 0);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &glMajor_);
    SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depthBits_);
    SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE, &stencilBits_);
    SDL_GL_GetDrawableSize(impl_->window, &drawableWidth_, &drawableHeight_);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            impl_->controller = SDL_GameControllerOpen(i);
            if (impl_->controller) {
                break;
            }
        }
    }

    return true;
}

void Platform::shutdown() {
    if (!impl_) {
        return;
    }
    if (relativeMouseCaptured_) {
        SDL_SetRelativeMouseMode(SDL_FALSE);
        relativeMouseCaptured_ = false;
    }
    if (impl_->controller) {
        SDL_GameControllerClose(impl_->controller);
        impl_->controller = nullptr;
    }
    if (impl_->glCtx) {
        SDL_GL_DeleteContext(impl_->glCtx);
        impl_->glCtx = nullptr;
    }
    if (impl_->window) {
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
        SDL_Quit();
    }
}

void Platform::setRelativeMouseCapture(bool enabled) {
    if (relativeMouseCaptured_ == enabled) {
        return;
    }
    if (SDL_SetRelativeMouseMode(enabled ? SDL_TRUE : SDL_FALSE) == 0) {
        relativeMouseCaptured_ = enabled;
    }
}

void Platform::pollEvents(InputState& outInput) {
    outInput = InputState{};
    if (!impl_->window) {
        outInput.quitRequested = true;
        return;
    }

    const float mouseSensitivity = 0.0024f;
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
            case SDL_QUIT:
                outInput.quitRequested = true;
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!impl_->controller && SDL_IsGameController(ev.cdevice.which)) {
                    impl_->controller = SDL_GameControllerOpen(ev.cdevice.which);
                }
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (impl_->controller) {
                    SDL_GameControllerClose(impl_->controller);
                    impl_->controller = nullptr;
                }
                break;
            case SDL_MOUSEMOTION:
                outInput.mouseYawDelta -= static_cast<float>(ev.motion.xrel) * mouseSensitivity;
                outInput.mousePitchDelta -= static_cast<float>(ev.motion.yrel) * mouseSensitivity;
                break;
            case SDL_MOUSEWHEEL:
                outInput.zoomDelta += static_cast<float>(ev.wheel.y);
                break;
            case SDL_KEYDOWN:
                if (!ev.key.repeat) {
                    switch (ev.key.keysym.sym) {
                        case SDLK_ESCAPE:
                            outInput.quitRequested = true;
                            break;
                        case SDLK_F1:
                        case SDLK_TAB:
                            outInput.toggleCameraModePressed = true;
                            break;
                        case SDLK_F12:
                        case SDLK_PRINTSCREEN:
                            outInput.screenshotPressed = true;
                            break;
                        case SDLK_o:
                        case SDLK_F9:
                            outInput.exportObjPressed = true;
                            break;
                        case SDLK_F3:
                        case SDLK_v:
                            outInput.toggleWireframePressed = true;
                            break;
                        case SDLK_BACKSPACE:
                            outInput.undoPressed = true;
                            break;
                        case SDLK_r:
                            outInput.resetLevelPressed = true;
                            break;
                        case SDLK_1:
                            outInput.requestedLevelIndex = 0;
                            break;
                        case SDLK_2:
                            outInput.requestedLevelIndex = 1;
                            break;
                        case SDLK_RIGHTBRACKET:
                        case SDLK_n:
                            outInput.nextLevelPressed = true;
                            break;
                        case SDLK_LEFTBRACKET:
                        case SDLK_p:
                            outInput.prevLevelPressed = true;
                            break;
                        case SDLK_f:
                            outInput.grabPressed = true;
                            break;
                        default:
                            break;
                    }
                }
                break;
            default:
                break;
        }
    }

    SDL_GL_GetDrawableSize(impl_->window, &drawableWidth_, &drawableHeight_);

    const Uint8* keys = SDL_GetKeyboardState(nullptr);
    if (keys[SDL_SCANCODE_A]) outInput.moveX -= 1.0f;
    if (keys[SDL_SCANCODE_D]) outInput.moveX += 1.0f;
    if (keys[SDL_SCANCODE_S]) outInput.moveY -= 1.0f;
    if (keys[SDL_SCANCODE_W]) outInput.moveY += 1.0f;

    if (keys[SDL_SCANCODE_Q]) outInput.zoomAxis -= 1.0f;
    if (keys[SDL_SCANCODE_E]) outInput.zoomAxis += 1.0f;

    if (keys[SDL_SCANCODE_LEFT]) outInput.rotateYawInput -= 1.0f;
    if (keys[SDL_SCANCODE_RIGHT]) outInput.rotateYawInput += 1.0f;
    if (keys[SDL_SCANCODE_UP]) outInput.rotatePitchInput += 1.0f;
    if (keys[SDL_SCANCODE_DOWN]) outInput.rotatePitchInput -= 1.0f;
    if (keys[SDL_SCANCODE_Z]) outInput.rotateRollInput -= 1.0f;
    if (keys[SDL_SCANCODE_C]) outInput.rotateRollInput += 1.0f;

    outInput.shiftDown = (keys[SDL_SCANCODE_LSHIFT] != 0) || (keys[SDL_SCANCODE_RSHIFT] != 0);

    const Uint32 mouseMask = SDL_GetMouseState(nullptr, nullptr);
    outInput.mouseLeftDown = (mouseMask & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    outInput.mouseRightDown = (mouseMask & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
    outInput.mouseMiddleDown = (mouseMask & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;

    bool rawGrabDown = outInput.mouseLeftDown || keys[SDL_SCANCODE_F];
    bool rawSecondaryDown = outInput.mouseRightDown;
    bool rawJumpDown = (keys[SDL_SCANCODE_SPACE] != 0);

    if (impl_->controller) {
        SDL_GameController* pad = impl_->controller;
        const float lx = applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX));
        const float ly = -applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY));
        const float rx = applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX));
        const float ry = -applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY));
        const float l2 = applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT), 0.1f);
        const float r2 = applyDeadzone(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT), 0.1f);

        outInput.moveX = std::clamp(outInput.moveX + lx, -1.0f, 1.0f);
        outInput.moveY = std::clamp(outInput.moveY + ly, -1.0f, 1.0f);
        outInput.stickLookX = -rx;
        outInput.stickLookY = ry;
        outInput.zoomAxis = std::clamp(outInput.zoomAxis + r2 - l2, -1.f, 1.f);

        const bool selectHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK) != 0;
        const bool fnHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_GUIDE) != 0;
        const bool startHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START) != 0;
        const bool l1Held = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
        const bool r1Held = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
        const bool aHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A) != 0;
        const bool bHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B) != 0;
        const bool xHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X) != 0;
        const bool yHeld = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y) != 0;
        const bool dpLeft = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
        const bool dpRight = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
        const bool dpUp = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        const bool dpDown = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;

        if ((selectHeld || fnHeld) && startHeld) {
            outInput.quitRequested = true;
        }

        const bool comboMode = selectHeld && l1Held;
        const bool comboShot = (fnHeld || selectHeld) && r1Held;
        const bool comboReset = selectHeld && yHeld;
        const bool comboUndo = selectHeld && bHeld;
        const bool comboNext = selectHeld && dpRight;
        const bool comboPrev = selectHeld && dpLeft;

        if (comboMode && !impl_->prevComboMode) outInput.toggleCameraModePressed = true;
        if (comboShot && !impl_->prevComboShot) outInput.screenshotPressed = true;
        if (comboReset && !impl_->prevComboReset) outInput.resetLevelPressed = true;
        if (comboUndo && !impl_->prevComboUndo) outInput.undoPressed = true;
        if (comboNext && !impl_->prevComboNext) outInput.nextLevelPressed = true;
        if (comboPrev && !impl_->prevComboPrev) outInput.prevLevelPressed = true;

        impl_->prevComboMode = comboMode;
        impl_->prevComboShot = comboShot;
        impl_->prevComboReset = comboReset;
        impl_->prevComboUndo = comboUndo;
        impl_->prevComboNext = comboNext;
        impl_->prevComboPrev = comboPrev;

        if (!selectHeld && !fnHeld) {
            rawGrabDown = rawGrabDown || r1Held || aHeld;
            rawSecondaryDown = rawSecondaryDown || l1Held || xHeld;
            rawJumpDown = rawJumpDown || bHeld;
            if (dpLeft) outInput.rotateRollInput -= 1.0f;
            if (dpRight) outInput.rotateRollInput += 1.0f;
            if (dpUp) outInput.rotatePitchInput += 1.0f;
            if (dpDown) outInput.rotatePitchInput -= 1.0f;
        }
    }

    const float moveLenSq = outInput.moveX * outInput.moveX + outInput.moveY * outInput.moveY;
    if (moveLenSq > 1.0f) {
        const float invLen = 1.0f / std::sqrt(moveLenSq);
        outInput.moveX *= invLen;
        outInput.moveY *= invLen;
    }

    outInput.grabHeld = rawGrabDown;
    outInput.grabPressed = outInput.grabPressed || (rawGrabDown && !impl_->prevGrabDown);
    outInput.grabReleased = (!rawGrabDown && impl_->prevGrabDown);
    impl_->prevGrabDown = rawGrabDown;

    outInput.secondaryHeld = rawSecondaryDown;
    outInput.secondaryPressed = (rawSecondaryDown && !impl_->prevSecondaryDown);
    impl_->prevSecondaryDown = rawSecondaryDown;

    outInput.jumpHeld = rawJumpDown;
    outInput.jumpPressed = (rawJumpDown && !impl_->prevJumpDown);
    impl_->prevJumpDown = rawJumpDown;
}

void Platform::swapBuffers() {
    if (impl_ && impl_->window) {
        SDL_GL_SwapWindow(impl_->window);
    }
}

double Platform::nowSeconds() const {
    if (!impl_ || impl_->perfFreq == 0) {
        return 0.0;
    }
    return static_cast<double>(SDL_GetPerformanceCounter() - impl_->startCounter) /
           static_cast<double>(impl_->perfFreq);
}

void Platform::setAmbientLedRgb(float r, float g, float b) {
    // Optional TrimUI Brick Pro ambient LED hook via env override; safe no-op on desktop.
    const char* ledPath = std::getenv("AXIOM_TRIMUI_LED_PATH");
    if (!ledPath || ledPath[0] == '\0') {
        return;
    }
    FILE* fp = std::fopen(ledPath, "w");
    if (fp) {
        const int ir = std::clamp(static_cast<int>(r * 255.0f), 0, 255);
        const int ig = std::clamp(static_cast<int>(g * 255.0f), 0, 255);
        const int ib = std::clamp(static_cast<int>(b * 255.0f), 0, 255);
        std::fprintf(fp, "%d %d %d\n", ir, ig, ib);
        std::fclose(fp);
    }
}

std::string Platform::resolveAssetPath(const std::string& relativeAssetPath) const {
    if (fileExists(relativeAssetPath)) {
        return relativeAssetPath;
    }
    const std::string p1 = basePath_ + relativeAssetPath;
    if (fileExists(p1)) {
        return p1;
    }
    const std::string p2 = basePath_ + "../../" + relativeAssetPath;
    if (fileExists(p2)) {
        return p2;
    }
    return relativeAssetPath;
}

std::string Platform::screenshotDirectory() const {
    const char* envDir = std::getenv("AXIOM_SCREENSHOT_DIR");
    if (envDir && envDir[0] != '\0') {
        return envDir;
    }
    return "screenshots";
}

std::string Platform::exportDirectory() const {
    const char* envDir = std::getenv("AXIOM_EXPORT_DIR");
    if (envDir && envDir[0] != '\0') {
        return envDir;
    }
    return "exports";
}

bool Platform::ensureDirectory(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    std::string cur;
    cur.reserve(path.size());
    for (size_t i = 0; i < path.size(); ++i) {
        const char ch = path[i];
        cur.push_back(ch);
        if (ch == '/' && cur.size() > 1) {
            ::mkdir(cur.c_str(), 0755);
        }
    }
    ::mkdir(cur.c_str(), 0755);
    struct stat st {};
    return (::stat(cur.c_str(), &st) == 0) && S_ISDIR(st.st_mode);
}

} // namespace axiom::platform
