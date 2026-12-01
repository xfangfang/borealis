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
#include <cctype>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>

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
    const RenderAPIEntry RENDER_APIS[] = {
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

    RenderAPI apiFromEnvironment()
    {
        const char* value = std::getenv("BOREALIS_RENDERER");
        if (!value || !*value)
            return RenderAPI::AUTO;

        std::string name(value);

        auto iequals = [](const std::string& a, const char* b)
        {
            std::string other(b);
            return std::equal(a.begin(), a.end(), other.begin(), other.end(),
                [](unsigned char x, unsigned char y)
                { return std::tolower(x) == std::tolower(y); });
        };

        for (const auto& entry : RENDER_APIS)
        {
            if (iequals(name, entry.name))
                return entry.api;
        }

        Logger::warning("Unknown BOREALIS_RENDERER value '{}', falling back to auto", name);
        return RenderAPI::AUTO;
    }

    bool isCompiledIn(RenderAPI api)
    {
        for (const auto& entry : RENDER_APIS)
            if (entry.api == api) return true;
        return false;
    }
} // namespace

const char* renderAPIName(RenderAPI api)
{
    for (const auto& entry : RENDER_APIS)
    {
        if (entry.api == api)
            return entry.name;
    }
    return "auto";
}

// Resolution order: RENDER_API_DEFAULT, BOREALIS_RENDERER, then the compiled-in preference.
RenderAPI VideoRender::resolveAPI()
{
    RenderAPI api = VideoRender::RENDER_API_DEFAULT != RenderAPI::AUTO
        ? VideoRender::RENDER_API_DEFAULT
        : apiFromEnvironment();

    if (api != RenderAPI::AUTO && isCompiledIn(api))
        return api;

    return std::size(RENDER_APIS) > 0 ? RENDER_APIS[0].api : RenderAPI::AUTO;
}

std::unique_ptr<VideoRender> VideoRender::create(
    RenderAPI api, void* nativeWindow, int width, int height)
{
    if (api == RenderAPI::AUTO)
        api = VideoRender::resolveAPI();

    Logger::info("Creating render: {}", renderAPIName(api));

    switch (api)
    {
#ifdef BOREALIS_USE_OPENGL
        case RenderAPI::OPENGL:
            return std::make_unique<OpenGLRender>(nativeWindow);
#endif
#ifdef BOREALIS_USE_D3D11
        case RenderAPI::D3D11:
            return std::make_unique<D3D11Render>(nativeWindow, width, height);
#endif
#ifdef BOREALIS_USE_METAL
        case RenderAPI::METAL:
            return std::make_unique<MetalRender>(nativeWindow, width, height);
#endif
        default:
            break;
    }

    Logger::error("Render backend '{}' is not available in this build", renderAPIName(api));
    return nullptr;
}

} // namespace brls
