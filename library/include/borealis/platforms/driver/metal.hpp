/*
    Copyright 2024 Borealis contributors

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

#ifdef BOREALIS_USE_METAL

#include <borealis/core/video.hpp>

namespace brls
{

class MetalRender : public VideoRender
{
  public:
    MetalRender(void* nativeWindow, int width, int height);
    ~MetalRender() override;

    RenderAPI getAPI() const override { return RenderAPI::METAL; }
    NVGcontext* getNVGContext() override { return this->nvgContext; }

    void beginFrame() override;
    void clear(NVGcolor color) override;
    void endFrame() override;
    void setSwapInterval(int interval) override;
    void onFramebufferResized(int drawableWidth, int drawableHeight) override;

  private:
    // Opaque MetalContext*, kept as void* to avoid Objective-C types here.
    void* context          = nullptr;
    NVGcontext* nvgContext = nullptr;
    void* metalView        = nullptr;
};

} // namespace brls

#endif // BOREALIS_USE_METAL
