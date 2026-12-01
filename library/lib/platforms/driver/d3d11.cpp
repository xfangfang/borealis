#include <borealis/platforms/driver/d3d11.hpp>
#include <borealis/core/logger.hpp>
#define NANOVG_D3D11_IMPLEMENTATION
#include <nanovg_d3d11.h>
#include <versionhelpers.h>
#ifdef __ALLOW_TEARING__
#include <dxgi1_6.h>
#endif
#ifdef __GLFW__
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#elif defined(__SDL2__)
#include <SDL_syswm.h>
#else
#error "The D3D11 backend needs a window library (__GLFW__ or __SDL2__)."
#endif
#ifdef __WINRT__
#include <windows.ui.core.h>
#endif

namespace brls
{

static const int SwapChainBufferCount    = 2;
static const DXGI_SAMPLE_DESC sampleDesc = { 1, 0 };

#ifdef __GLFW__
D3D11Render::D3D11Render(void* nativeWindow, int width, int height)
{
    HWND hWnd = glfwGetWin32Window(static_cast<GLFWwindow*>(nativeWindow));
    this->initDX(hWnd, nullptr, width, height);
}
#elif defined(__SDL2__)
D3D11Render::D3D11Render(void* nativeWindow, int width, int height)
{
    auto* window = static_cast<SDL_Window*>(nativeWindow);

    SDL_SysWMinfo wi;
    SDL_GetVersion(&wi.version);
    if (!SDL_GetWindowWMInfo(window, &wi))
    {
        Logger::error("D3D11: SDL_GetWindowWMInfo failed: {}", SDL_GetError());
        return;
    }
#ifdef __WINRT__
    // winrt 代码需要特别编译
    ABI::Windows::UI::Core::ICoreWindow* coreWindow = nullptr;
    if (FAILED(wi.info.winrt.window->QueryInterface(&coreWindow)))
    {
        return;
    }
    this->initDX(nullptr, coreWindow, width, height);
#else
    this->initDX(wi.info.win.window, nullptr, width, height);
#endif
}
#endif

D3D11Render::~D3D11Render()
{
    if (this->nvgContext)
    {
        nvgDeleteD3D11(this->nvgContext);
        this->nvgContext = nullptr;
    }
    this->unInitDX();
}

bool D3D11Render::initDX(HWND hWnd, IUnknown* coreWindow, int width, int height)
{
    HRESULT hr = S_OK;

    IDXGIDevice* dxgiDevice    = nullptr;
    IDXGIAdapter* dxgiAdapter  = nullptr;
    IDXGIFactory2* dxgiFactory = nullptr;

    // CoreWindow (WinRT) composition requires a BGRA capable device.
    UINT flags = coreWindow ? D3D11_CREATE_DEVICE_BGRA_SUPPORT : 0;

    static const D3D_DRIVER_TYPE driverAttempts[] = {
        D3D_DRIVER_TYPE_HARDWARE,
        D3D_DRIVER_TYPE_WARP,
        D3D_DRIVER_TYPE_REFERENCE,
    };

    static const D3D_FEATURE_LEVEL levelAttempts[] = {
        D3D_FEATURE_LEVEL_11_1, // Direct3D 11.1 SM 6
        D3D_FEATURE_LEVEL_11_0, // Direct3D 11.0 SM 5
        D3D_FEATURE_LEVEL_10_1, // Direct3D 10.1 SM 4
        D3D_FEATURE_LEVEL_10_0, // Direct3D 10.0 SM 4
        D3D_FEATURE_LEVEL_9_3, // Direct3D 9.3  SM 3
        D3D_FEATURE_LEVEL_9_2, // Direct3D 9.2  SM 2
        D3D_FEATURE_LEVEL_9_1, // Direct3D 9.1  SM 2
    };

    for (size_t driver = 0; driver < ARRAYSIZE(driverAttempts); driver++)
    {
        hr = D3D11CreateDevice(
            nullptr,
            driverAttempts[driver],
            nullptr,
            flags,
            levelAttempts,
            ARRAYSIZE(levelAttempts),
            D3D11_SDK_VERSION,
            &this->device,
            nullptr,
            &this->deviceContext);

        if (SUCCEEDED(hr))
        {
            break;
        }
    }
    if (SUCCEEDED(hr))
    {
        hr = this->device->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
    }
    if (SUCCEEDED(hr))
    {
        hr = dxgiDevice->GetAdapter(&dxgiAdapter);
    }
    if (SUCCEEDED(hr))
    {
        DXGI_ADAPTER_DESC adapterDesc;
        if (SUCCEEDED(dxgiAdapter->GetDesc(&adapterDesc)))
        {
            char adapterName[128] = {};
            WideCharToMultiByte(CP_UTF8, 0, adapterDesc.Description, -1, adapterName, sizeof(adapterName), nullptr, nullptr);
            Logger::info("D3D11: Adapter {}", adapterName);
        }
        hr = dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory));
    }

    if (SUCCEEDED(hr))
    {
        DXGI_SWAP_CHAIN_DESC1 swapDesc;
        ZeroMemory(&swapDesc, sizeof(swapDesc));
        swapDesc.SampleDesc.Count   = sampleDesc.Count;
        swapDesc.SampleDesc.Quality = sampleDesc.Quality;
        swapDesc.Format             = DXGI_FORMAT_R8G8B8A8_UNORM;
        swapDesc.Stereo             = FALSE;
        // UAV is required for libplacebo to treat the wrapped back buffer as
        // blit_dst on FL11+ (it emulates blits with compute shaders). Only
        // DXGI 1.2 swap chains accept this usage.
        swapDesc.BufferUsage        = DXGI_USAGE_RENDER_TARGET_OUTPUT |
                                      DXGI_USAGE_SHADER_INPUT |
                                      DXGI_USAGE_UNORDERED_ACCESS;
        swapDesc.BufferCount        = SwapChainBufferCount;
        swapDesc.Flags              = 0;
        swapDesc.Scaling            = DXGI_SCALING_STRETCH;
        if (IsWindows10OrGreater()) {
            swapDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        } else {
            swapDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        }
#ifdef __WINRT__
        if (IsWindows8OrGreater())
        {
            swapDesc.Scaling = DXGI_SCALING_NONE;
        }
        else
        {
            swapDesc.Scaling = DXGI_SCALING_STRETCH;
        }
#endif
#if WINAPI_FAMILY == WINAPI_FAMILY_PHONE_APP
        swapDesc.Scaling    = DXGI_SCALING_STRETCH;
        swapDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
#endif
        // this->sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        if (coreWindow)
        {
            hr = dxgiFactory->CreateSwapChainForCoreWindow(
                this->device,
                coreWindow,
                &swapDesc,
                nullptr,
                &this->swapChain);
        }
        else
        {
            hr = dxgiFactory->CreateSwapChainForHwnd(
                this->device,
                hWnd,
                &swapDesc,
                nullptr,
                nullptr,
                &this->swapChain);
        }
    }
    D3D_API_RELEASE(dxgiDevice);
    D3D_API_RELEASE(dxgiAdapter);
    D3D_API_RELEASE(dxgiFactory);

    // Builds the views; the swap chain is already at the right size.
    if (SUCCEEDED(hr) && !this->onFramebufferSize(width, height, true))
    {
        hr = E_FAIL;
    }

    if (SUCCEEDED(hr))
    {
        this->nvgContext = nvgCreateD3D11(this->device, NVG_ANTIALIAS | NVG_STENCIL_STROKES);
        if (!this->nvgContext) hr = E_FAIL;
    }

    if (FAILED(hr))
    {
        Logger::error("D3D11: Failed init {:#010x}", hr);
        this->unInitDX();

        // Show the failure even when no debugger is attached.
        char errorText[256] = { 0 };
        FormatMessage(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                      nullptr, hr, 0, errorText, sizeof(errorText), nullptr);
        MessageBox(nullptr, errorText, "Init D3D11 Failed", MB_ICONERROR);
        return false;
    }

    return true;
}

void D3D11Render::unInitDX()
{
    // Detach RTs
    if (this->deviceContext)
    {
        ID3D11RenderTargetView* viewList[1] = { nullptr };
        this->deviceContext->OMSetRenderTargets(1, viewList, nullptr);
    }
    D3D_API_RELEASE(this->deviceContext);
    D3D_API_RELEASE(this->device);
    D3D_API_RELEASE(this->swapChain);
    D3D_API_RELEASE(this->backBuffer);
    D3D_API_RELEASE(this->renderTargetView);
    D3D_API_RELEASE(this->depthStencilView);
}

bool D3D11Render::onFramebufferSize(int width, int height, bool init)
{
    if (width <= 0 || height <= 0)
        return true;

    HRESULT hr = S_OK;

    ID3D11Texture2D* depthStencil       = nullptr;
    ID3D11RenderTargetView* viewList[1] = { nullptr };
    this->deviceContext->OMSetRenderTargets(1, viewList, nullptr);

    D3D_API_RELEASE(this->renderTargetView);
    D3D_API_RELEASE(this->depthStencilView);
    D3D_API_RELEASE(this->backBuffer);

    if (!init)
    {
        hr = this->swapChain->ResizeBuffers(SwapChainBufferCount, width, height, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr))
        {
            return false;
        }
    }

    hr = this->swapChain->GetBuffer(0, IID_PPV_ARGS(&this->backBuffer));
    if (FAILED(hr))
    {
        return false;
    }

    hr = this->device->CreateRenderTargetView(this->backBuffer, nullptr, &this->renderTargetView);
    if (FAILED(hr))
    {
        return false;
    }

    D3D11_TEXTURE2D_DESC texDesc;
    texDesc.ArraySize          = 1;
    texDesc.BindFlags          = D3D11_BIND_DEPTH_STENCIL;
    texDesc.CPUAccessFlags     = 0;
    texDesc.Format             = DXGI_FORMAT_D24_UNORM_S8_UINT;
    texDesc.Height             = (UINT)height;
    texDesc.Width              = (UINT)width;
    texDesc.MipLevels          = 1;
    texDesc.MiscFlags          = 0;
    texDesc.SampleDesc.Count   = sampleDesc.Count;
    texDesc.SampleDesc.Quality = sampleDesc.Quality;
    texDesc.Usage              = D3D11_USAGE_DEFAULT;

    hr = this->device->CreateTexture2D(&texDesc, nullptr, &depthStencil);
    if (FAILED(hr))
    {
        return false;
    }

    D3D11_DEPTH_STENCIL_VIEW_DESC depthViewDesc;
    depthViewDesc.Format             = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthViewDesc.ViewDimension      = (sampleDesc.Count > 1) ? D3D11_DSV_DIMENSION_TEXTURE2DMS : D3D11_DSV_DIMENSION_TEXTURE2D;
    depthViewDesc.Flags              = 0;
    depthViewDesc.Texture2D.MipSlice = 0;

    hr = this->device->CreateDepthStencilView(depthStencil, &depthViewDesc, &this->depthStencilView);
    D3D_API_RELEASE(depthStencil);
    if (FAILED(hr))
    {
        return false;
    }

    D3D11_VIEWPORT viewport;
    viewport.Width    = (float)width;
    viewport.Height   = (float)height;
    viewport.MaxDepth = 1.0f;
    viewport.MinDepth = 0.0f;
    viewport.TopLeftX = 0.0f;
    viewport.TopLeftY = 0.0f;
    this->deviceContext->RSSetViewports(1, &viewport);

    return true;
}

void D3D11Render::clear(NVGcolor color)
{
    if (!this->deviceContext || !this->renderTargetView || !this->depthStencilView)
        return;

    float clearColor[4] = { color.r, color.g, color.b, color.a };
    this->deviceContext->ClearRenderTargetView(this->renderTargetView, clearColor);
    this->deviceContext->ClearDepthStencilView(this->depthStencilView, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 0.0f, 0);
}

void D3D11Render::beginFrame()
{
    if (!this->deviceContext || !this->renderTargetView)
        return;

    this->deviceContext->OMSetRenderTargets(1, &this->renderTargetView, this->depthStencilView);
}

void D3D11Render::endFrame()
{
    if (!this->swapChain) return;

    // https://learn.microsoft.com/zh-cn/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-present
    DXGI_PRESENT_PARAMETERS presentParameters;
    ZeroMemory(&presentParameters, sizeof(DXGI_PRESENT_PARAMETERS));
    HRESULT hr = this->swapChain->Present1(interval, 0, &presentParameters);

    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        Logger::error("D3D11: device lost ({:#010x})", hr);
}

void D3D11Render::setSwapInterval(int value)
{
    if (value < 0 || value > 4) return;
    this->interval = value;
}

void D3D11Render::onFramebufferResized(int drawableWidth, int drawableHeight)
{
    if (!this->swapChain || drawableWidth <= 0 || drawableHeight <= 0)
        return;

    if (!this->onFramebufferSize(drawableWidth, drawableHeight))
        Logger::error("D3D11: framebuffer resize failed, render targets invalid");
}

}
