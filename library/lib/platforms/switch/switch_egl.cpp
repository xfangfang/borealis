/*
Copyright 2020 Adubbz
Copyright 2020-2021 Luis Scheurenbrand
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

#ifdef USE_EGL

#include <borealis/core/application.hpp>
#include <borealis/platforms/switch/switch_egl.hpp>

#include <GLES3/gl3.h>
#define NANOVG_GLES3_IMPLEMENTATION
#include <nanovg_gl.h>
#include <cmath>

#define HANDHELD_WIDTH 1280.0f
#define HANDHELD_HEIGHT 720.0f

#define DOCKED_WIDTH 1920.f
#define DOCKED_HEIGHT 1080.f

namespace brls
{

SwitchEGLContext::SwitchEGLContext()
{
    Result rc = appletGetDefaultDisplayResolutionChangeEvent(&this->defaultDisplayResolutionChangeEvent);
    if (R_FAILED(rc))
    {
        Logger::warning("switch: failed to get default display resolution change event ({:#x}), falling back to operation mode change event", rc);
        this->displayResolutionChangeEventReady = false;
    }

    this->updateWindowSize();

    this->eglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (this->eglDisplay == EGL_NO_DISPLAY || !eglInitialize(this->eglDisplay, nullptr, nullptr))
    {
        fatal(fmt::format("switch: eglInitialize failed (0x{:x})", eglGetError()));
    }

    eglBindAPI(EGL_OPENGL_ES_API);

    const EGLint configAttributes[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE,
    };
    EGLConfig config = nullptr;
    EGLint configCount = 0;
    if (!eglChooseConfig(this->eglDisplay, configAttributes, &config, 1, &configCount) || configCount == 0)
    {
        fatal(fmt::format("switch: eglChooseConfig failed (0x{:x})", eglGetError()));
    }

    this->eglSurface = eglCreateWindowSurface(this->eglDisplay, config, nwindowGetDefault(), nullptr);
    if (this->eglSurface == EGL_NO_SURFACE)
    {
        fatal(fmt::format("switch: eglCreateWindowSurface failed (0x{:x})", eglGetError()));
    }

    const EGLint contextAttributes[] = {
        EGL_CONTEXT_MAJOR_VERSION, 3,
        EGL_NONE,
    };
    this->eglContext = eglCreateContext(this->eglDisplay, config, EGL_NO_CONTEXT, contextAttributes);
    if (this->eglContext == EGL_NO_CONTEXT)
    {
        fatal(fmt::format("switch: eglCreateContext failed (0x{:x})", eglGetError()));
    }

    if (!eglMakeCurrent(this->eglDisplay, this->eglSurface, this->eglSurface, this->eglContext))
    {
        fatal(fmt::format("switch: eglMakeCurrent failed (0x{:x})", eglGetError()));
    }

    Logger::info("switch: GL Vendor: {}", reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
    Logger::info("switch: GL Renderer: {}", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    Logger::info("switch: GL Version: {}", reinterpret_cast<const char*>(glGetString(GL_VERSION)));

    this->nvgContext = nvgCreateGLES3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
    if (!this->nvgContext)
    {
        fatal("switch: nvgCreateGLES3 failed");
    }

    glViewport(0, 0, static_cast<GLsizei>(this->framebufferWidth), static_cast<GLsizei>(this->framebufferHeight));
    Application::setWindowSize(roundf(this->framebufferWidth), roundf(this->framebufferHeight));
    setSwapInterval(VideoContext::swapInterval);
}

void SwitchEGLContext::updateWindowSize()
{
    int32_t width = 0, height = 0;
    Result rc = appletGetDefaultDisplayResolution(&width, &height);
    if (R_SUCCEEDED(rc) && width > 0 && height > 0)
    {
        this->framebufferWidth  = static_cast<float>(width);
        this->framebufferHeight = static_cast<float>(height);
    }
    else
    {
        switch (appletGetOperationMode())
        {
            case AppletOperationMode_Handheld:
                this->framebufferWidth  = HANDHELD_WIDTH;
                this->framebufferHeight = HANDHELD_HEIGHT;
                break;
            case AppletOperationMode_Console:
                this->framebufferWidth  = DOCKED_WIDTH;
                this->framebufferHeight = DOCKED_HEIGHT;
                break;
            default:
                return;
        }
    }

    nwindowSetDimensions(nwindowGetDefault(),
        static_cast<u32>(roundf(this->framebufferWidth)),
        static_cast<u32>(roundf(this->framebufferHeight)));

    if (this->eglContext != EGL_NO_CONTEXT)
    {
        glViewport(0, 0,
            static_cast<GLsizei>(roundf(this->framebufferWidth)),
            static_cast<GLsizei>(roundf(this->framebufferHeight)));
    }

    Application::onWindowResized(roundf(this->framebufferWidth), roundf(this->framebufferHeight));
}

void SwitchEGLContext::clear(NVGcolor color)
{
    glClearColor(color.r, color.g, color.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void SwitchEGLContext::resetState()
{
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
}

void SwitchEGLContext::resetFramebuffer()
{
    Logger::info("switch: resetFramebuffer");
    this->updateWindowSize();
}

void SwitchEGLContext::beginFrame()
{
    if (this->displayResolutionChangeEventReady &&
        R_SUCCEEDED(eventWait(&this->defaultDisplayResolutionChangeEvent, 0)))
    {
        this->resetFramebuffer();
    }
}

void SwitchEGLContext::endFrame()
{
    eglSwapBuffers(this->eglDisplay, this->eglSurface);
}

void SwitchEGLContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
    if (this->eglDisplay != EGL_NO_DISPLAY)
        eglSwapInterval(this->eglDisplay, interval);
}

void SwitchEGLContext::appletCallback(AppletHookType hookType)
{
    if (hookType == AppletHookType_OnOperationMode && !this->displayResolutionChangeEventReady)
        resetFramebuffer();
}

NVGcontext* SwitchEGLContext::getNVGContext()
{
    return this->nvgContext;
}

SwitchEGLContext::~SwitchEGLContext()
{
    if (this->nvgContext)
    {
        nvgDeleteGLES3(this->nvgContext);
        this->nvgContext = nullptr;
    }
    if (this->eglDisplay != EGL_NO_DISPLAY)
    {
        eglMakeCurrent(this->eglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (this->eglContext != EGL_NO_CONTEXT)
            eglDestroyContext(this->eglDisplay, this->eglContext);
        if (this->eglSurface != EGL_NO_SURFACE)
            eglDestroySurface(this->eglDisplay, this->eglSurface);
        eglTerminate(this->eglDisplay);
        this->eglDisplay = EGL_NO_DISPLAY;
    }
}

double SwitchEGLContext::getScaleFactor()
{
    return 1.0;
}

} // namespace brls

#endif // USE_EGL
