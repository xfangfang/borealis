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

#include <borealis/platforms/driver/opengl.hpp>

#if defined(ANDROID)
#include <borealis/core/thread.hpp>
#endif

#ifdef __PSV__
#include <GLES2/gl2.h>
#elif defined(PS4)
#include <orbis/Pigletv2VSH.h>
#else
#include <glad/glad.h>
#endif

#ifdef __GLFW__
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#elif defined(__SDL2__)
#include <SDL2/SDL.h>
#endif

#if defined(USE_GLES2)
#define NANOVG_GLES2_IMPLEMENTATION
#elif defined(USE_GLES3)
#define NANOVG_GLES3_IMPLEMENTATION
#elif defined(USE_GL2)
#define NANOVG_GL2_IMPLEMENTATION
#else
#define NANOVG_GL3_IMPLEMENTATION
#endif
#include <nanovg_gl.h>

namespace brls
{

OpenGLRender::OpenGLRender(void* nativeWindow) : nativeWindow(nativeWindow)
{
#ifdef USE_GLES2
    this->nvgContext = nvgCreateGLES2(0);
#elif defined(USE_GLES3)
    this->nvgContext = nvgCreateGLES3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif defined(USE_GL2)
    this->nvgContext = nvgCreateGL2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#else
    this->nvgContext = nvgCreateGL3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#endif
}

OpenGLRender::~OpenGLRender()
{
    if (!this->nvgContext)
        return;
#ifdef USE_GLES2
    nvgDeleteGLES2(this->nvgContext);
#elif defined(USE_GLES3)
    nvgDeleteGLES3(this->nvgContext);
#elif defined(USE_GL2)
    nvgDeleteGL2(this->nvgContext);
#else
    nvgDeleteGL3(this->nvgContext);
#endif
    this->nvgContext = nullptr;
}

void OpenGLRender::beginFrame()
{
}

void OpenGLRender::clear(NVGcolor color)
{
    glClearColor(color.r, color.g, color.b, color.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
}

void OpenGLRender::endFrame()
{
#ifdef __GLFW__
    glfwSwapBuffers(static_cast<GLFWwindow*>(this->nativeWindow));
#elif defined(__SDL2__)
    SDL_GL_SwapWindow(static_cast<SDL_Window*>(this->nativeWindow));
#endif
}

void OpenGLRender::setSwapInterval(int interval)
{
#ifdef __GLFW__
    glfwSwapInterval(interval);
#elif defined(__SDL2__)
    SDL_GL_SetSwapInterval(interval);
#endif
}

void OpenGLRender::resetState()
{
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
}

void OpenGLRender::onFramebufferResized(int drawableWidth, int drawableHeight)
{
#if defined(ANDROID)
    // glViewport must run on the main thread on Android.
    brls::sync([drawableWidth, drawableHeight]()
        { glViewport(0, 0, drawableWidth, drawableHeight); });
#else
    glViewport(0, 0, drawableWidth, drawableHeight);
#endif
}

} // namespace brls
