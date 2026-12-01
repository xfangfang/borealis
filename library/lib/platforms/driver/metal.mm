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

#include <borealis/platforms/driver/metal.hpp>

#include <borealis/core/logger.hpp>

#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>

#include <nanovg_mtl.h>

#ifdef __GLFW__
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#elif defined(__SDL2__)
#include <SDL2/SDL.h>
#include <SDL2/SDL_metal.h>
#include <SDL2/SDL_syswm.h>
#else
#error "The Metal backend needs a window library (__GLFW__ or __SDL2__)."
#endif

namespace
{
    // Everything Metal needs for one window. Owned by MetalRender::context.
    struct MetalContext
    {
        id<MTLDevice> device  = nil;
        CAMetalLayer* layer   = nil;
        NSWindow* window      = nil;
    };
}

namespace brls
{

MetalRender::MetalRender(void* nativeWindow, int width, int height)
{
    auto* ctx     = new MetalContext();
    this->context = ctx;

    NSWindow* nswin = nil;
#ifdef __GLFW__
    nswin = glfwGetCocoaWindow(static_cast<GLFWwindow*>(nativeWindow));
#elif defined(__SDL2__)
    auto* sdlWindow = static_cast<SDL_Window*>(nativeWindow);

    SDL_SysWMinfo wi;
    SDL_GetVersion(&wi.version);
    if (!SDL_GetWindowWMInfo(sdlWindow, &wi))
    {
        Logger::error("metal: SDL_GetWindowWMInfo failed: {}", SDL_GetError());
        return;
    }
    nswin = wi.info.cocoa.window;

    this->metalView = SDL_Metal_CreateView(sdlWindow);
    if (!this->metalView)
    {
        Logger::error("metal: SDL_Metal_CreateView failed: {}", SDL_GetError());
        return;
    }
#else
    (void)nativeWindow;
#endif
    if (!nswin)
    {
        Logger::error("metal: no native window available");
        return;
    }

    ctx->window = nswin;
    ctx->device = MTLCreateSystemDefaultDevice();
    if (!ctx->device)
    {
        Logger::error("metal: MTLCreateSystemDefaultDevice returned nil");
        return;
    }

#ifdef __SDL2__
    ctx->layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(
        static_cast<SDL_MetalView>(this->metalView));
    if (!ctx->layer)
    {
        Logger::error("metal: SDL_Metal_GetLayer returned nil");
        return;
    }
    ctx->layer.device      = ctx->device;
    ctx->layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
#else
    ctx->layer                  = [CAMetalLayer layer];
    ctx->layer.device           = ctx->device;
    ctx->layer.pixelFormat      = MTLPixelFormatBGRA8Unorm;
    nswin.contentView.layer      = ctx->layer;
    nswin.contentView.wantsLayer = YES;
#endif

    // Size the drawable up front so the first frame is correct without waiting
    // for a resize event.
    if (width > 0 && height > 0)
        ctx->layer.drawableSize = CGSizeMake(width, height);

    this->nvgContext = nvgCreateMTL((__bridge void*)ctx->layer,
        NVG_STENCIL_STROKES | NVG_ANTIALIAS);
    if (!this->nvgContext)
        Logger::error("metal: nvgCreateMTL failed");
}

MetalRender::~MetalRender()
{
    if (this->nvgContext)
    {
        nvgDeleteMTL(this->nvgContext);
        this->nvgContext = nullptr;
    }
    delete static_cast<MetalContext*>(this->context);
    this->context = nullptr;
#ifdef __SDL2__
    if (this->metalView)
    {
        SDL_Metal_DestroyView(static_cast<SDL_MetalView>(this->metalView));
        this->metalView = nullptr;
    }
#endif
}

void MetalRender::beginFrame()
{
}

void MetalRender::clear(NVGcolor color)
{
    if (this->nvgContext)
        mnvgClearWithColor(this->nvgContext, nvgRGBAf(color.r, color.g, color.b, color.a));
}

void MetalRender::endFrame()
{
    // nvgEndFrame presents the drawable for the Metal backend.
}

void MetalRender::setSwapInterval(int interval)
{
    // CAMetalLayer is in sync with the display; nothing to change.
    (void)interval;
}

void MetalRender::onFramebufferResized(int drawableWidth, int drawableHeight)
{
    auto* ctx = static_cast<MetalContext*>(this->context);
    if (!ctx || !ctx->layer)
        return;
    ctx->layer.drawableSize = CGSizeMake(drawableWidth, drawableHeight);
}

} // namespace brls
