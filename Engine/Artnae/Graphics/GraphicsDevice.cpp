#include "GraphicsDevice.h"

#include <SDL3/SDL.h>
#include <glad/gl.h>

#include <utility>

namespace Artnae
{
    struct GraphicsDevice::Impl
    {
        SDL_Window* NativeWindow = nullptr;
        SDL_GLContext Context = nullptr;
    };

    GraphicsDevice::GraphicsDevice() = default;

    GraphicsDevice::~GraphicsDevice()
    {
        Destroy();
    }

    bool GraphicsDevice::Create(Window& window, std::string* error)
    {
        if (error)
            error->clear();
        if (IsReady())
        {
            if (error)
                *error = "Graphics device is already initialized.";
            return false;
        }

        auto* nativeWindow = static_cast<SDL_Window*>(window.GetNativeHandle());
        if (!nativeWindow)
        {
            if (error)
                *error = "Cannot create a graphics device for a closed window.";
            return false;
        }

        auto implementation = std::make_unique<Impl>();
        implementation->NativeWindow = nativeWindow;
        implementation->Context = SDL_GL_CreateContext(nativeWindow);
        if (!implementation->Context)
        {
            if (error)
                *error = SDL_GetError();
            return false;
        }
        if (!SDL_GL_MakeCurrent(nativeWindow, implementation->Context))
        {
            if (error)
                *error = SDL_GetError();
            SDL_GL_DestroyContext(implementation->Context);
            return false;
        }

        if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress)))
        {
            if (error)
                *error = "Failed to load OpenGL 3.3 functions.";
            SDL_GL_DestroyContext(implementation->Context);
            return false;
        }

        // Swap interval support varies between drivers; rendering remains usable without it.
        SDL_GL_SetSwapInterval(1);
        m_Impl = std::move(implementation);
        return true;
    }

    void GraphicsDevice::Destroy() noexcept
    {
        if (!m_Impl)
            return;
        if (m_Impl->Context)
        {
            SDL_GL_MakeCurrent(m_Impl->NativeWindow, nullptr);
            SDL_GL_DestroyContext(m_Impl->Context);
        }
        m_Impl.reset();
    }

    bool GraphicsDevice::IsReady() const noexcept
    {
        return m_Impl && m_Impl->NativeWindow && m_Impl->Context;
    }

    bool GraphicsDevice::GetDrawableSize(int& width, int& height) const noexcept
    {
        if (!IsReady())
            return false;
        return SDL_GetWindowSizeInPixels(m_Impl->NativeWindow, &width, &height);
    }

    bool GraphicsDevice::Present() noexcept
    {
        if (!IsReady())
            return false;
        SDL_GL_SwapWindow(m_Impl->NativeWindow);
        return true;
    }
}
