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

#include <borealis/core/logger.hpp>
#include <borealis/core/video.hpp>

#ifdef BOREALIS_USE_OPENGL
#include <borealis/platforms/driver/opengl.hpp>
#endif
#ifdef BOREALIS_USE_D3D11
#include <borealis/platforms/driver/d3d11.hpp>
#endif
#ifdef BOREALIS_USE_METAL
#include <borealis/platforms/driver/metal.hpp>
#endif

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>

#if !defined(BOREALIS_USE_OPENGL) && !defined(BOREALIS_USE_D3D11)
#error "render.cpp requires BOREALIS_USE_OPENGL or BOREALIS_USE_D3D11"
#endif

namespace brls
{

namespace
{
    struct RenderAPIEntry
    {
        RenderAPI api;
        const char* name;
    };

    // Only compiled-in backends are listed; the order is the preference order.
    const RenderAPIEntry apis[] = {
#ifdef BOREALIS_USE_D3D11
        { RenderAPI::D3D11, "D3D11" },
#endif
#ifdef BOREALIS_USE_METAL
        { RenderAPI::METAL, "Metal" },
#endif
#ifdef BOREALIS_USE_OPENGL
        { RenderAPI::OPENGL, "OpenGL" },
#endif
    };

    int slotIndex(RenderAPI api)
    {
        for (size_t i = 0; i < std::size(apis); ++i)
            if (apis[i].api == api) return (int)i;
        return -1;
    }

    RenderAPI apiFromEnvironment()
    {
        const char* value = std::getenv("BOREALIS_RENDERER");
        if (!value || !*value)
            return RenderAPI::AUTO;

        std::string name(value);
        for (const auto& entry : apis)
        {
            if (name.size() == std::strlen(entry.name)
                && std::equal(name.begin(), name.end(), entry.name,
                    [](char a, char b)
                    { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); }))
                return entry.api;
        }

        Logger::warning("Unknown BOREALIS_RENDERER value '{}', falling back to auto", name);
        return RenderAPI::AUTO;
    }

    std::array<std::weak_ptr<VideoRender>, std::size(apis)> slots;
    std::mutex slotsMutex;
} // namespace

const char* renderAPIName(RenderAPI api)
{
    for (const auto& entry : apis)
    {
        if (entry.api == api)
            return entry.name;
    }
    return "auto";
}

// Resolution order: RENDER_API_DEFAULT, BOREALIS_RENDERER, then the compiled-in preference.
RenderAPI VideoRender::resolveAPI()
{
    RenderAPI wanted = VideoRender::RENDER_API_DEFAULT != RenderAPI::AUTO
        ? VideoRender::RENDER_API_DEFAULT
        : apiFromEnvironment();

    return slotIndex(wanted) >= 0 ? wanted : apis[0].api;
}

std::shared_ptr<VideoRender> VideoRender::create(
    RenderAPI api, void* nativeWindow, int width, int height)
{
    if (api == RenderAPI::AUTO)
        api = VideoRender::resolveAPI();

    const int index = slotIndex(api);
    if (index < 0)
    {
        Logger::error("Render backend '{}' is not available in this build", renderAPIName(api));
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(slotsMutex);

    if (auto existing = slots[index].lock())
    {
        Logger::warning("Render backend '{}' already alive, reusing the existing instance",
            renderAPIName(api));
        return existing;
    }

    Logger::info("Creating render: {}", renderAPIName(api));

    std::shared_ptr<VideoRender> instance;
    switch (api)
    {
#ifdef BOREALIS_USE_OPENGL
        case RenderAPI::OPENGL:
            instance = std::make_shared<OpenGLRender>(nativeWindow);
            break;
#endif
#ifdef BOREALIS_USE_D3D11
        case RenderAPI::D3D11:
            instance = std::make_shared<D3D11Render>(nativeWindow, width, height);
            break;
#endif
#ifdef BOREALIS_USE_METAL
        case RenderAPI::METAL:
            instance = std::make_shared<MetalRender>(nativeWindow, width, height);
            break;
#endif
        default:
            Logger::error("Render backend '{}' has no compiler support", renderAPIName(api));
            return nullptr;
    }

    if (!instance->getNVGContext())
    {
        Logger::error("Render backend '{}' failed to initialize", renderAPIName(api));
        return nullptr;
    }

    slots[index] = instance;
    return instance;
}

} // namespace brls
