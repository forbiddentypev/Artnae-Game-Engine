#pragma once

#include "Camera.h"

#include <Math/Math.h>
#include <Window/Window.h>

#include <array>
#include <memory>
#include <string>

namespace Artnae
{
    struct RenderColor
    {
        // Components are normalized to the range [0, 1].
        float R = 0.0f;
        float G = 0.0f;
        float B = 0.0f;
        float A = 1.0f;
    };

    class Renderer
    {
    public:
        Renderer();
        ~Renderer();

        Renderer(const Renderer&) = delete;
        Renderer& operator=(const Renderer&) = delete;

        [[nodiscard]] bool Create(Window& window, std::string* error = nullptr);
        void Destroy() noexcept;
        [[nodiscard]] bool IsReady() const noexcept;

        [[nodiscard]] bool GetOutputSize(int& width, int& height) const noexcept;
        [[nodiscard]] bool BeginFrame(RenderColor clearColor) noexcept;
        [[nodiscard]] bool DrawTriangle(const std::array<Math::Vector2, 3>& points, RenderColor color) noexcept;
        [[nodiscard]] bool EndFrame() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
