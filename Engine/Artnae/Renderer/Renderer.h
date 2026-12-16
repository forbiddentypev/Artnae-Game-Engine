#pragma once

#include "Camera.h"

#include <Math/Math.h>
#include <Window/Window.h>

#include <memory>
#include <span>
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

    struct RenderVertex
    {
        Math::Vector3 Position{0.0f};
        RenderColor Color{};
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
        [[nodiscard]] bool DrawIndexedTriangles(
            std::span<const RenderVertex> vertices,
            std::span<const std::uint32_t> indices,
            const Math::Matrix4& model,
            const Math::Matrix4& view,
            const Math::Matrix4& projection) noexcept;
        [[nodiscard]] bool EndFrame() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
