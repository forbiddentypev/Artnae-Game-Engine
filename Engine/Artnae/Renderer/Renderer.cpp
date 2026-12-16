#include "Renderer.h"

#include <SDL3/SDL.h>

#include <utility>

namespace Artnae
{
    struct Renderer::Impl
    {
        SDL_Renderer* NativeRenderer = nullptr;
    };

    Renderer::Renderer() = default;

    Renderer::~Renderer()
    {
        Destroy();
    }

    bool Renderer::Create(Window& window, std::string* error)
    {
        if (error)
            error->clear();

        if (IsReady())
        {
            if (error)
                *error = "Renderer is already initialized.";
            return false;
        }

        auto* nativeWindow = static_cast<SDL_Window*>(window.GetNativeHandle());
        if (!nativeWindow)
        {
            if (error)
                *error = "Cannot create a renderer for a closed window.";
            return false;
        }

        auto implementation = std::make_unique<Impl>();
        SDL_Renderer* nativeRenderer = SDL_CreateRenderer(nativeWindow, nullptr);
        if (!nativeRenderer)
        {
            if (error)
                *error = SDL_GetError();
            return false;
        }

        implementation->NativeRenderer = nativeRenderer;
        m_Impl = std::move(implementation);
        return true;
    }

    void Renderer::Destroy() noexcept
    {
        if (!m_Impl)
            return;
        if (m_Impl->NativeRenderer)
            SDL_DestroyRenderer(m_Impl->NativeRenderer);
        m_Impl.reset();
    }

    bool Renderer::IsReady() const noexcept
    {
        return m_Impl && m_Impl->NativeRenderer;
    }

    bool Renderer::GetOutputSize(int& width, int& height) const noexcept
    {
        return IsReady() && SDL_GetRenderOutputSize(m_Impl->NativeRenderer, &width, &height);
    }

    bool Renderer::BeginFrame(RenderColor clearColor) noexcept
    {
        if (!IsReady())
            return false;
        return SDL_SetRenderDrawColorFloat(
                m_Impl->NativeRenderer, clearColor.R, clearColor.G, clearColor.B, clearColor.A) &&
            SDL_RenderClear(m_Impl->NativeRenderer);
    }

    bool Renderer::DrawTriangle(const std::array<Math::Vector2, 3>& points, RenderColor color) noexcept
    {
        if (!IsReady())
            return false;

        const SDL_FColor vertexColor{color.R, color.G, color.B, color.A};
        const SDL_Vertex vertices[] = {
            {{points[0].x, points[0].y}, vertexColor, {0.0f, 0.0f}},
            {{points[1].x, points[1].y}, vertexColor, {0.0f, 0.0f}},
            {{points[2].x, points[2].y}, vertexColor, {0.0f, 0.0f}}
        };
        constexpr int indices[] = {0, 1, 2};
        return SDL_RenderGeometry(m_Impl->NativeRenderer, nullptr, vertices, 3, indices, 3);
    }

    bool Renderer::EndFrame() noexcept
    {
        if (!IsReady())
            return false;
        return SDL_RenderPresent(m_Impl->NativeRenderer);
    }
}
