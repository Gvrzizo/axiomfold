#include "engine/math/CayleyKlein.h"

#include <GLES3/gl3.h>
#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>

int main(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-check") == 0) {
            const auto pH = axiom::math::liftPoint(-1.0, {1.0, 0.0, 0.0});
            const auto pS = axiom::math::liftPoint(+1.0, {1.0, 0.0, 0.0});
            const double errH = std::abs(axiom::math::innerProductMK(-1.0, pH, pH) - 1.0);
            const double errS = std::abs(axiom::math::innerProductMK(+1.0, pS, pS) - 1.0);
            std::printf("AXIOM // FOLD M0 kernel OK (errH=%.2e, errS=%.2e)\n", errH, errS);
            return (errH < 1e-12 && errS < 1e-12) ? 0 : 1;
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window* window = SDL_CreateWindow(
        "AXIOM // FOLD",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        1024,
        768,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN
    );
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glCtx = SDL_GL_CreateContext(window);
    if (!glCtx) {
        // Fallback to OpenGL ES 2.0 context if host driver only exposes ES 2.0.
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        glCtx = SDL_GL_CreateContext(window);
    }
    if (!glCtx) {
        std::fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    SDL_GL_SetSwapInterval(1);

    int glMajor = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &glMajor);
    int depthBits = 0;
    int stencilBits = 0;
    SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depthBits);
    SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE, &stencilBits);

    std::printf(
        "[AXIOM // FOLD] Renderer: %s | GLES: %s | D%dS%d\n",
        reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
        reinterpret_cast<const char*>(glGetString(GL_VERSION)),
        depthBits,
        stencilBits
    );

    SDL_GameController* pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) {
                break;
            }
        }
    }

    bool running = true;
    const Uint64 freq = SDL_GetPerformanceFrequency();
    const Uint64 t0 = SDL_GetPerformanceCounter();

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_ESCAPE) {
                running = false;
            } else if (ev.type == SDL_CONTROLLERBUTTONDOWN &&
                       ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                running = false;
            }
        }

        const double elapsed = static_cast<double>(SDL_GetPerformanceCounter() - t0) /
                               static_cast<double>(freq);
        // Smoothly oscillate curvature K in [-1, +1] to drive ambient color preview in M0.
        const double K = std::sin(elapsed * 0.8);
        const float r = static_cast<float>((K < 0.0) ? (0.08 - 0.18 * K) : (0.08 + 0.22 * K));
        const float g = static_cast<float>(0.11 + 0.08 * (1.0 - std::abs(K)));
        const float b = static_cast<float>((K < 0.0) ? (0.18 - 0.14 * K) : (0.14 - 0.08 * K));

        int w = 1024;
        int h = 768;
        SDL_GL_GetDrawableSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(r, g, b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

        if (glMajor >= 3) {
            // PowerVR Rogue GE8300 TBDR Golden Rule: discard ephemeral D24S8 tiles before swap.
            const GLenum discardAttachments[2] = {GL_DEPTH, GL_STENCIL};
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, discardAttachments);
        }

        SDL_GL_SwapWindow(window);
    }

    if (pad) {
        SDL_GameControllerClose(pad);
    }
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
