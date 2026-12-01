/*
    Copyright 2023 zeromake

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
#include <d3d11.h>
#include <d3d11_1.h>

#include <borealis/core/video.hpp>

namespace brls
{

// Direct3D 11 backend; the window must be created without a client API.
class D3D11Render : public VideoRender
{
  public:
    D3D11Render(void* nativeWindow, int width, int height);
    ~D3D11Render() override;

    RenderAPI getAPI() const override { return RenderAPI::D3D11; }
    NVGcontext* getNVGContext() override { return this->nvgContext; }

    void beginFrame() override;
    void clear(NVGcolor color) override;
    void endFrame() override;
    void setSwapInterval(int interval) override;
    void onFramebufferResized(int drawableWidth, int drawableHeight) override;

    // Owned by this renderer; do not Release() or keep past the window lifetime.
    ID3D11Device* getDevice() const { return this->device; }
    ID3D11DeviceContext* getDeviceContext() const { return this->deviceContext; }
    // Back buffer of the swap chain, owned by this renderer. Do not Release().
    ID3D11Texture2D* getBackBuffer() const { return this->backBuffer; }

  private:
    bool initDX(HWND window, IUnknown* coreWindow, int width, int height);
    void unInitDX();
    bool onFramebufferSize(int width, int height, bool init = false);

    ID3D11Device* device                     = nullptr;
    ID3D11DeviceContext* deviceContext       = nullptr;
    IDXGISwapChain1* swapChain               = nullptr;
    ID3D11Texture2D* backBuffer              = nullptr;
    ID3D11RenderTargetView* renderTargetView = nullptr;
    ID3D11DepthStencilView* depthStencilView = nullptr;
    int interval                             = 1;

    NVGcontext* nvgContext = nullptr;
};

} // namespace brls
