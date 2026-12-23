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

#include <borealis/core/application.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/core/video.hpp>
#include <borealis/platforms/glfw/glfw_video.hpp>

#ifdef BOREALIS_USE_OPENGL
#include <glad/glad.h>
#endif

#if defined(__linux__) || defined(_WIN32)
#include "stb_image.h"
#ifdef USE_LIBROMFS
#include <romfs/romfs.hpp>
#else
#include <unistd.h>
#endif
#endif

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace brls
{

static int mini(int x, int y)
{
    return x < y ? x : y;
}

static int maxi(int x, int y)
{
    return x > y ? x : y;
}

static GLFWmonitor* getCurrentMonitor(GLFWwindow* window)
{
    int nmonitors, i;
    int wx, wy, ww, wh;
    int mx, my, mw, mh;
    int overlap, bestoverlap;
    GLFWmonitor* bestmonitor;
    GLFWmonitor** monitors;
    const GLFWvidmode* mode;

    bestoverlap = 0;
    bestmonitor = NULL;

    glfwGetWindowPos(window, &wx, &wy);
    glfwGetWindowSize(window, &ww, &wh);
    monitors = glfwGetMonitors(&nmonitors);

    for (i = 0; i < nmonitors; i++)
    {
        mode = glfwGetVideoMode(monitors[i]);
        glfwGetMonitorPos(monitors[i], &mx, &my);
        mw = mode->width;
        mh = mode->height;

        overlap = maxi(0, mini(wx + ww, mx + mw) - maxi(wx, mx)) * maxi(0, mini(wy + wh, my + mh) - maxi(wy, my));

        if (bestoverlap < overlap)
        {
            bestoverlap = overlap;
            bestmonitor = monitors[i];
        }
    }

    return bestmonitor;
}

static GLFWmonitor* getAvailableMonitor(int index, int x, int y, int w, int h)
{
    int count;
    auto** monitors      = glfwGetMonitors(&count);
    GLFWmonitor* monitor = nullptr;
    if (index < count)
        monitor = monitors[index];
    else
        return nullptr;

    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    int monitorX, monitorY;
    glfwGetMonitorPos(monitor, &monitorX, &monitorY);

    if (x < monitorX || y < monitorY || x + w > mode->width + monitorX || y + h > mode->height + monitorY)
        return nullptr;
    return monitor;
}

static void glfwStoreWindowSize(GLFWwindow* window, int width, int height)
{
    float xScale = 1.0f, yScale = 1.0f;
    glfwGetWindowContentScale(window, &xScale, &yScale);
    VideoContext::sizeW = (uint32_t)(width / (xScale > 0.f ? xScale : 1.0f));
    VideoContext::sizeH = (uint32_t)(height / (yScale > 0.f ? yScale : 1.0f));
}

static void glfwWindowFramebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    if (!width || !height)
        return;

    int wWidth = width, wHeight = height;
    glfwGetWindowSize(window, &wWidth, &wHeight);
    if (wWidth <= 0 || wHeight <= 0) return;

    if (auto* self = static_cast<GLFWVideoContext*>(glfwGetWindowUserPointer(window)))
        self->onFramebufferResized(wWidth, wHeight, width, height);

    Application::onWindowResized(wWidth, wHeight);

    if (!VideoContext::FULLSCREEN)
    {
        glfwStoreWindowSize(window, wWidth, wHeight);
    }
}

static void glfwWindowPositionCallback(GLFWwindow* window, int windowXPos, int windowYPos)
{
    Application::onWindowReposition(windowXPos, windowYPos);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::posX = (float)windowXPos;
        VideoContext::posY = (float)windowYPos;
    }
}

GLFWVideoContext::GLFWVideoContext(const std::string& windowTitle, uint32_t windowWidth, uint32_t windowHeight, float windowX, float windowY)
{
    if (!glfwInit())
    {
        fatal("glfw: failed to initialize");
    }

    // The client API must be decided before the window exists.
    RenderAPI api = VideoRender::resolveAPI();

    if (api == RenderAPI::OPENGL)
    {
#if defined(USE_GLES2)
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(USE_GLES3)
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#elif defined(USE_GL2)
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 2);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_FALSE);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_ANY_PROFILE);
#elif defined(__SWITCH__)
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#elif defined(__linux__) || defined(__APPLE__)
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#if defined(USE_EGL)
        glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
#endif
#ifdef __APPLE__
        glfwWindowHint(GLFW_COCOA_GRAPHICS_SWITCHING, GL_TRUE);
#endif
#endif
    }
    else
    {
        // Non-OpenGL backends talk to the native window directly.
        glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    }

#if defined(__APPLE__) || defined(__linux__) || defined(_WIN32)
    // If the window appears outside the screen, using the default settings
    GLFWmonitor* monitor = nullptr;
    if (!std::isnan(windowX) && !std::isnan(windowY))
        monitor = getAvailableMonitor(VideoContext::monitorIndex, (int)windowX, (int)windowY, (int)windowWidth, (int)windowHeight);

    if (monitor == nullptr)
    {
        windowX      = NAN;
        windowY      = NAN;
        windowWidth  = Application::ORIGINAL_WINDOW_WIDTH;
        windowHeight = Application::ORIGINAL_WINDOW_HEIGHT;
        monitor      = glfwGetPrimaryMonitor();
    }
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);
    glfwWindowHint(GLFW_RED_BITS, mode->redBits);
    glfwWindowHint(GLFW_GREEN_BITS, mode->greenBits);
    glfwWindowHint(GLFW_BLUE_BITS, mode->blueBits);
    glfwWindowHint(GLFW_REFRESH_RATE, mode->refreshRate);
    glfwWindowHint(GLFW_AUTO_ICONIFY, 0);
#ifdef GLFW_SOFT_FULLSCREEN
    glfwWindowHint(GLFW_SOFT_FULLSCREEN, 1);
#endif
#if defined(_WIN32) || defined(__linux__)
    glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
#endif
#endif

// create window
#if defined(__linux__) || defined(_WIN32) || defined(__APPLE__)
    if (VideoContext::FULLSCREEN)
    {
        this->window = glfwCreateWindow(mode->width, mode->height, windowTitle.c_str(), monitor, nullptr);
#ifdef _WIN32
        // glfw will disable screen sleep when in full-screen mode
        // We will cancel it here and let the application handle this issue internally
        // X11 and wayland may have similar issues
        SetThreadExecutionState(ES_CONTINUOUS);
#endif
    }
    else
#endif
    {
        this->window = glfwCreateWindow((int)windowWidth, (int)windowHeight, windowTitle.c_str(), nullptr, nullptr);
    }

    if (!this->window)
    {
        glfwTerminate();
        fatal("glfw: Failed to create window");
        return;
    }

#if defined(__linux__) || defined(_WIN32)
    // Set window icon
    GLFWimage images[1];
#ifdef USE_LIBROMFS
    try
    {
        auto& icon       = romfs::get("icon/icon.png");
        images[0].pixels = stbi_load_from_memory((stbi_uc*)icon.data(), icon.size(), &images[0].width, &images[0].height, 0, 4);
        glfwSetWindowIcon(this->window, 1, images);
    }
    catch (...)
    {
    }
#else
    const char* icon_path = BRLS_ASSET("icon/icon.png");
    if (access(icon_path, F_OK) != -1)
    {
        images[0].pixels = stbi_load(icon_path, &images[0].width, &images[0].height, 0, 4);
        glfwSetWindowIcon(this->window, 1, images);
    }
#endif
#endif

#if defined(__APPLE__) || defined(__linux__) || defined(_WIN32)
    // Set window position
    if (!VideoContext::FULLSCREEN)
    {
        // Work in physical pixels to match GLFW's Win32 window/monitor APIs.
        float xScale = 1.0f, yScale = 1.0f;
        glfwGetWindowContentScale(this->window, &xScale, &yScale);
        if (xScale <= 0.f) xScale = 1.0f;
        if (yScale <= 0.f) yScale = 1.0f;
        int pixelWidth  = (int)(windowWidth * xScale);
        int pixelHeight = (int)(windowHeight * yScale);

        // Shrink the window to fit the monitor when it is too large
        float scale = std::min((float)mode->width * 0.8f / pixelWidth,
            (float)mode->height * 0.8f / pixelHeight);
        if (scale < 1.0f)
        {
            pixelWidth  = (int)(pixelWidth * scale);
            pixelHeight = (int)(pixelHeight * scale);
            windowWidth  = (uint32_t)(pixelWidth / xScale);
            windowHeight = (uint32_t)(pixelHeight / yScale);
            glfwSetWindowSize(this->window, pixelWidth, pixelHeight);
            Logger::info("glfwShrinkWindow {}x{} scale {}", pixelWidth, pixelHeight, scale);
        }

        if (!std::isnan(windowX) && !std::isnan(windowY))
        {
            glfwSetWindowPos(this->window, (int)windowX, (int)windowY);
        }
        else
        {
            // When there is no specified window position, center the window
            glfwSetWindowPos(this->window, (mode->width - pixelWidth) / 2,
                (mode->height - pixelHeight) / 2);
        }
    }
#endif

    // Configure window
    glfwSetInputMode(window, GLFW_STICKY_KEYS, GLFW_TRUE);
#ifdef __APPLE__
    // Make the touchpad click normally
    glfwSetInputMode(window, GLFW_STICKY_MOUSE_BUTTONS, GLFW_TRUE);
#endif
    glfwSetFramebufferSizeCallback(window, glfwWindowFramebufferSizeCallback);
    glfwSetWindowPosCallback(window, glfwWindowPositionCallback);
    // Needed by the size callback to forward resizes to the renderer.
    glfwSetWindowUserPointer(window, this);

    if (api == RenderAPI::OPENGL)
    {
#ifdef BOREALIS_USE_OPENGL
        glfwMakeContextCurrent(window);
        // Load OpenGL routines using glad
        gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);

        Logger::info("glfw: GL Vendor: {}", (const char*)glGetString(GL_VENDOR));
        Logger::info("glfw: GL Renderer: {}", (const char*)glGetString(GL_RENDERER));
        Logger::info("glfw: GL Version: {}", (const char*)glGetString(GL_VERSION));
#endif
    }
    Logger::info("glfw: GLFW Version: {}.{}.{}", GLFW_VERSION_MAJOR, GLFW_VERSION_MINOR, GLFW_VERSION_REVISION);

    // Initialize the runtime-selected renderer.
    this->render = VideoRender::create(api, this->window, (int)windowWidth, (int)windowHeight);
    if (!this->render || !this->render->getNVGContext())
    {
        Logger::error("glfw: unable to init nanovg");
        fatal("glfw: unable to initialize the NanoVG graphics context");
    }
    setSwapInterval(VideoContext::swapInterval);

    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    int wWidth, wHeight;
    glfwGetWindowSize(window, &wWidth, &wHeight);
    this->onFramebufferResized(wWidth, wHeight, width, height);
    Application::setWindowSize(wWidth, wHeight);

    int xPos, yPos;
    glfwGetWindowPos(window, &xPos, &yPos);
    Application::setWindowPosition(xPos, yPos);

    if (!VideoContext::FULLSCREEN)
    {
        glfwStoreWindowSize(window, wWidth, wHeight);
        VideoContext::posX  = (float)xPos;
        VideoContext::posY  = (float)yPos;
    }

#ifdef __SWITCH__
    this->monitor    = glfwGetPrimaryMonitor();
    const char* name = glfwGetMonitorName(monitor);
    brls::Logger::info("glfw: Monitor: {}", name);
#endif
}

void GLFWVideoContext::beginFrame()
{
    this->render->beginFrame();
#if defined(__SWITCH__)
    const GLFWvidmode* r = glfwGetVideoMode(monitor);

    if (oldWidth != r->width || oldHeight != r->height)
    {
        oldWidth  = r->width;
        oldHeight = r->height;

        glfwSetWindowSize(window, r->width, r->height);
    }
#endif
}

void GLFWVideoContext::endFrame()
{
    this->render->endFrame();
}

void GLFWVideoContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
    this->render->setSwapInterval(interval);
}

void GLFWVideoContext::onFramebufferResized(int width, int height, int drawableWidth, int drawableHeight)
{
    this->scaleFactor = width > 0 ? drawableWidth * 1.0 / width : 1.0;
    this->render->onFramebufferResized(drawableWidth, drawableHeight);
}

void GLFWVideoContext::clear(NVGcolor color)
{
    this->render->clear(color);
}

void GLFWVideoContext::resetState()
{
    this->render->resetState();
}

double GLFWVideoContext::getScaleFactor()
{
    return this->scaleFactor;
}

GLFWVideoContext::~GLFWVideoContext()
{
    if (this->render && this->render.use_count() > 1)
    {
        Logger::warning("glfw: renderer still referenced by {} other owners; its NanoVG context will outlive the window",
            this->render.use_count() - 1);
    }
    this->render.reset();

    glfwDestroyWindow(this->window);
    glfwTerminate();
}

NVGcontext* GLFWVideoContext::getNVGContext()
{
    return this->render->getNVGContext();
}

int GLFWVideoContext::getCurrentMonitorIndex()
{
    if (!this->window)
        return 0;

    int count;
    auto* monitor   = getCurrentMonitor(this->window);
    auto** monitors = glfwGetMonitors(&count);
    for (int i = 0; i < count; i++)
    {
        if (monitor == monitors[i])
            return i;
    }
    return 0;
}

void GLFWVideoContext::fullScreen(bool fs)
{
    VideoContext::FULLSCREEN = fs;

    brls::Logger::info("Set fullscreen: {}", fs);
    if (fs)
    {
        GLFWmonitor* monitor    = getCurrentMonitor(this->window);
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);

        VideoContext::monitorIndex = getCurrentMonitorIndex();
        glfwSetWindowMonitor(this->window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
#ifdef _WIN32
        // glfw will disable screen sleep when in full-screen mode
        // We will cancel it here and let the application handle this issue internally
        // X11 and wayland may have similar issues
        if (!Application::getPlatform()->isScreenDimmingDisabled())
        {
            SetThreadExecutionState(ES_CONTINUOUS);
        }
#endif
    }
    else
    {
        GLFWmonitor* monitor    = glfwGetWindowMonitor(this->window);
        // already in windowed mode
        if (monitor == nullptr)
            return;
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        int monitorX, monitorY;
        glfwGetMonitorPos(monitor, &monitorX, &monitorY);
        glfwRestoreWindow(this->window);

        if (sizeW == 0 || sizeH == 0 || posX < monitorX || posY < monitorY || posX + sizeW > mode->width + monitorX || posY + sizeH > mode->height + monitorY)
        {
            int width  = Application::ORIGINAL_WINDOW_WIDTH;
            int height = Application::ORIGINAL_WINDOW_HEIGHT;
            // If the window appears outside the screen, using the default settings
            glfwSetWindowMonitor(this->window, nullptr, fabs(mode->width - width) / 2,
                fabs(mode->height - height) / 2, width, height, GLFW_DONT_CARE);
        }
        else
        {
            // Set the window position and size
            glfwSetWindowMonitor(this->window, nullptr, (int)posX, (int)posY, (int)sizeW, (int)sizeH, mode->refreshRate);
        }
    }

    this->render->setSwapInterval(VideoContext::swapInterval);
}

GLFWwindow* GLFWVideoContext::getGLFWWindow()
{
    return this->window;
}

} // namespace brls
