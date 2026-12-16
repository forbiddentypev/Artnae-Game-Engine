#include "Renderer.h"

#include <atomic>
#include <unordered_map>
#include <utility>

namespace Artnae
{
    namespace
    {
        std::uint64_t NextMaterialId() noexcept
        {
            static std::atomic<std::uint64_t> next{1};
            auto id = next.fetch_add(1, std::memory_order_relaxed);
            if (id == 0)
                id = next.fetch_add(1, std::memory_order_relaxed);
            return id;
        }
    }

    struct Renderer::Impl
    {
        struct Material
        {
            ShaderHandle Shader;
            RenderColor Tint;
        };

        GraphicsDevice Device;
        std::unordered_map<std::uint64_t, Material> Materials;
    };

    Renderer::Renderer() = default;
    Renderer::~Renderer() { Destroy(); }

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
        auto implementation = std::make_unique<Impl>();
        if (!implementation->Device.Create(window, error))
            return false;
        m_Impl = std::move(implementation);
        return true;
    }

    void Renderer::Destroy() noexcept
    {
        if (!m_Impl)
            return;
        m_Impl->Materials.clear();
        m_Impl->Device.Destroy();
        m_Impl.reset();
    }

    bool Renderer::IsReady() const noexcept
    {
        return m_Impl && m_Impl->Device.IsReady();
    }

    bool Renderer::GetOutputSize(int& width, int& height) const noexcept
    {
        return IsReady() && m_Impl->Device.GetDrawableSize(width, height);
    }

    bool Renderer::BeginFrame(RenderColor clearColor) noexcept
    {
        return IsReady() && m_Impl->Device.BeginFrame(clearColor);
    }

    bool Renderer::CreateMesh(
        std::span<const RenderVertex> vertices,
        std::span<const std::uint32_t> indices,
        MeshHandle& mesh,
        std::string* error)
    {
        mesh = {};
        if (!IsReady())
        {
            if (error)
                *error = "Renderer is not initialized.";
            return false;
        }
        return m_Impl->Device.CreateMesh(vertices, indices, mesh, error);
    }

    void Renderer::DestroyMesh(MeshHandle mesh) noexcept
    {
        if (IsReady())
            m_Impl->Device.DestroyMesh(mesh);
    }

    bool Renderer::CreateShader(
        std::string_view vertexSource,
        std::string_view fragmentSource,
        ShaderHandle& shader,
        std::string* error)
    {
        shader = {};
        if (!IsReady())
        {
            if (error)
                *error = "Renderer is not initialized.";
            return false;
        }
        return m_Impl->Device.CreateShader(vertexSource, fragmentSource, shader, error);
    }

    bool Renderer::DestroyShader(ShaderHandle shader, std::string* error)
    {
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->Device.HasShader(shader))
        {
            if (error)
                *error = "Shader handle is invalid.";
            return false;
        }
        for (const auto& [id, material] : m_Impl->Materials)
        {
            (void)id;
            if (material.Shader == shader)
            {
                if (error)
                    *error = "Cannot destroy a shader while a material still references it.";
                return false;
            }
        }
        m_Impl->Device.DestroyShader(shader);
        return true;
    }

    bool Renderer::CreateMaterial(
        ShaderHandle shader,
        RenderColor tint,
        MaterialHandle& material,
        std::string* error)
    {
        material = {};
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->Device.HasShader(shader))
        {
            if (error)
                *error = "Cannot create a material with an invalid shader.";
            return false;
        }
        const auto id = NextMaterialId();
        m_Impl->Materials.emplace(id, Impl::Material{shader, tint});
        material.Value = id;
        return true;
    }

    void Renderer::DestroyMaterial(MaterialHandle material) noexcept
    {
        if (m_Impl && material)
            m_Impl->Materials.erase(material.Value);
    }

    bool Renderer::DrawMesh(
        MeshHandle mesh,
        MaterialHandle material,
        const Math::Matrix4& model,
        const Math::Matrix4& view,
        const Math::Matrix4& projection) noexcept
    {
        if (!IsReady() || !m_Impl->Device.HasMesh(mesh) || !material)
            return false;
        const auto found = m_Impl->Materials.find(material.Value);
        if (found == m_Impl->Materials.end())
            return false;
        const auto& [shader, tint] = found->second;
        return m_Impl->Device.DrawMesh(mesh, shader, tint, model, view, projection);
    }

    bool Renderer::EndFrame() noexcept
    {
        return IsReady() && m_Impl->Device.Present();
    }
}
