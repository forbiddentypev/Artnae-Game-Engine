#pragma once

#include "Camera.h"

#include <Graphics/Graphics.h>
#include <Math/Math.h>
#include <Window/Window.h>

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <cstdint>

namespace Artnae
{
    using RenderColor = GraphicsColor;

    using RenderVertex = GraphicsVertex;

    struct MaterialHandle
    {
        std::uint64_t Value = 0;
        [[nodiscard]] explicit operator bool() const noexcept { return Value != 0; }
        friend bool operator==(MaterialHandle, MaterialHandle) noexcept = default;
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
        [[nodiscard]] bool CreateMesh(
            std::span<const RenderVertex> vertices,
            std::span<const std::uint32_t> indices,
            MeshHandle& mesh,
            std::string* error = nullptr);
        void DestroyMesh(MeshHandle mesh) noexcept;
        [[nodiscard]] bool CreateShader(
            std::string_view vertexSource,
            std::string_view fragmentSource,
            ShaderHandle& shader,
            std::string* error = nullptr);
        [[nodiscard]] bool DestroyShader(ShaderHandle shader, std::string* error = nullptr);
        [[nodiscard]] bool CreateMaterial(
            ShaderHandle shader,
            RenderColor tint,
            MaterialHandle& material,
            std::string* error = nullptr);
        void DestroyMaterial(MaterialHandle material) noexcept;
        [[nodiscard]] bool DrawMesh(
            MeshHandle mesh,
            MaterialHandle material,
            const Math::Matrix4& model,
            const Math::Matrix4& view,
            const Math::Matrix4& projection) noexcept;
        [[nodiscard]] bool EndFrame() noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
