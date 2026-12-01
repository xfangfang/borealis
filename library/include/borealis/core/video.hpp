/*
    Copyright 2021 natinusala

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

#pragma once

#include <nanovg.h>

#include <cmath>
#include <cstdint>
#include <memory>

namespace brls
{

/**
 * Graphics API selected for rendering. AUTO picks the best compiled-in one.
 */
enum class RenderAPI
{
    AUTO = 0,
    OPENGL,
    D3D11,
    VULKAN,
    METAL,
};

/**
 * Name of a RenderAPI, for logging.
 */
const char* renderAPIName(RenderAPI api);

/**
 * Owns the NanoVG context, the frame lifecycle and presentation.
 */
class VideoRender
{
  public:
    virtual ~VideoRender() = default;

    /**
     * Renderer requested by the application; AUTO falls back to BOREALIS_RENDERER.
     */
    static inline RenderAPI RENDER_API_DEFAULT = RenderAPI::AUTO;

    /**
     * Picks the renderer to use; must be called before the window is created.
     */
    static RenderAPI resolveAPI();

    /**
     * Creates the renderer; returns nullptr if the backend is not compiled in.
     * Only one live instance per backend may exist at a time.
     */
    static std::shared_ptr<VideoRender> create(RenderAPI api, void* nativeWindow, int width, int height);

    virtual RenderAPI getAPI() const = 0;

    /**
     * May change over the renderer's lifetime, so never cache it.
     */
    virtual NVGcontext* getNVGContext() = 0;

    virtual void beginFrame()          = 0;
    virtual void clear(NVGcolor color) = 0;
    virtual void endFrame()            = 0;

    virtual void setSwapInterval(int interval) = 0;

    virtual void resetState() { }

    virtual void onFramebufferResized(int drawableWidth, int drawableHeight) = 0;
};

// A VideoContext is responsible for providing a nanovg context for the app
// (so by extension it manages all the graphics state as well as the window / context).
// The VideoContext implementation must also provide the nanovg implementation. As such, there
// can only be one VideoContext linked at any time in the binary.
// Context creation and teardown can be done in the constructor and destructor.
class VideoContext
{
  public:
    virtual ~VideoContext() = default;

    /**
     * Called at the beginning of every frame to clear the window
     */
    virtual void clear(NVGcolor color) = 0;

    /**
     * Called at the beginning of every frame to begin it.
     */
    virtual void beginFrame() = 0;

    /**
     * Called at the end of every frame to end it (swap buffers...).
     */
    virtual void endFrame() = 0;

    /**
     * Can be called by the application to reset the graphics
     * state, in case there is a need to use the graphics API
     * directly (for instance direct OpenGL calls).
     */
    virtual void resetState() = 0;

    /**
     * Scale factor between window size and drawable size.
     */
    virtual double getScaleFactor() = 0;

    /**
     * Full screen window at primary monitor.
     */
    virtual void fullScreen(bool fs) { }

    virtual NVGcontext* getNVGContext() = 0;

    virtual void setSwapInterval(int interval) = 0;

    /**
     * The renderer of this window, or nullptr when the platform drives the GPU itself.
     */
    virtual VideoRender* getRender() { return nullptr; }

    virtual int getCurrentMonitorIndex() { return 0; }

    static inline bool FULLSCREEN = false;

    /**
     * The position and size of the window in the last non-full-screen mode.
     */
    static inline float posX = NAN, posY = NAN;
    static inline uint32_t sizeW = 0, sizeH = 0;

    static inline int monitorIndex = 0;

    static inline int swapInterval = 1;
};

} // namespace brls
