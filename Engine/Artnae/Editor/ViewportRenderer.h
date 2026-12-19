#pragma once

#include <Renderer/Renderer.h>

#include <string>

namespace Artnae
{
    class Scene;
}

namespace Artnae::Editor
{
    class ViewportController;

    // Baseline editor viewport renderer. Later stages add sky, grid, and gizmo passes here.
    class ViewportRenderer
    {
    public:
        ViewportRenderer() = default;

        [[nodiscard]] bool Initialize(Renderer& renderer, std::string* error = nullptr);
        void Shutdown(Renderer& renderer) noexcept;
        [[nodiscard]] bool IsInitialized() const noexcept { return m_Initialized; }

        [[nodiscard]] bool Render(
            Renderer& renderer,
            RenderTargetHandle target,
            const Scene* scene,
            const ViewportController& controller,
            std::string* error = nullptr) noexcept;

    private:
        bool m_Initialized = false;
    };
}
