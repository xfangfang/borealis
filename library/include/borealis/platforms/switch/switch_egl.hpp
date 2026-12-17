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

#pragma once

#include <EGL/egl.h>
#include <switch.h>

#include <borealis/core/video.hpp>

typedef Event _LibNXEvent; // "Event" alone clashes with brls::Event

namespace brls
{

// Switch 2 EGL + OpenGL ES 3.0 (OunceVK) video context
class SwitchEGLContext : public VideoContext
{
  public:
    SwitchEGLContext();
    ~SwitchEGLContext() override;

    void clear(NVGcolor color) override;
    void resetState() override;
    void beginFrame() override;
    void endFrame() override;
    void setSwapInterval(int interval) override;
    double getScaleFactor() override;
    NVGcontext* getNVGContext() override;

    void appletCallback(AppletHookType hookType);

  private:
    _LibNXEvent defaultDisplayResolutionChangeEvent {};
    bool displayResolutionChangeEventReady = true;

    void resetFramebuffer();
    void updateWindowSize();

    float framebufferWidth  = 1280.0f;
    float framebufferHeight = 720.0f;

    EGLDisplay eglDisplay  = EGL_NO_DISPLAY;
    EGLContext eglContext  = EGL_NO_CONTEXT;
    EGLSurface eglSurface  = EGL_NO_SURFACE;
    NVGcontext* nvgContext = nullptr;
};

} // namespace brls
