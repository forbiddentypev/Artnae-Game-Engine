#include "Renderer.h"

#include <Scene/Scene.h>

#include <stb_image.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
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

        std::string Trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return value.substr(first, last - first + 1);
        }

        bool ReadTextFile(const std::filesystem::path& path, std::string& contents, std::string* error)
        {
            std::ifstream file(path, std::ios::binary);
            if (!file)
            {
                if (error)
                    *error = "Could not open file: " + path.string();
                return false;
            }
            std::ostringstream stream;
            stream << file.rdbuf();
            if (!file.good() && !file.eof())
            {
                if (error)
                    *error = "Could not read file: " + path.string();
                return false;
            }
            contents = stream.str();
            return true;
        }

        struct MaterialFileData
        {
            std::filesystem::path VertexShader;
            std::filesystem::path FragmentShader;
            std::filesystem::path Texture;
            RenderColor Tint{1.0f, 1.0f, 1.0f, 1.0f};
        };

        bool ParseTint(const std::string& value, RenderColor& tint)
        {
            std::string components = value;
            std::replace(components.begin(), components.end(), ',', ' ');
            std::istringstream values(components);
            std::string trailing;
            return static_cast<bool>(values >> tint.R >> tint.G >> tint.B >> tint.A) &&
                !(values >> trailing) &&
                std::isfinite(tint.R) && std::isfinite(tint.G) && std::isfinite(tint.B) && std::isfinite(tint.A);
        }

        bool ReadMaterialFile(
            const std::filesystem::path& path,
            MaterialFileData& data,
            std::string* error)
        {
            std::ifstream file(path);
            if (!file)
            {
                if (error)
                    *error = "Could not open material file: " + path.string();
                return false;
            }

            bool hasVertex = false;
            bool hasFragment = false;
            bool hasTint = false;
            bool hasTexture = false;
            const auto directory = path.parent_path();
            std::string line;
            std::size_t lineNumber = 0;
            while (std::getline(file, line))
            {
                ++lineNumber;
                line = Trim(std::move(line));
                if (line.empty() || line.starts_with('#'))
                    continue;

                const auto separator = line.find('=');
                if (separator == std::string::npos)
                {
                    if (error)
                        *error = "Expected key=value in " + path.string() + ":" + std::to_string(lineNumber);
                    return false;
                }
                const auto key = Trim(line.substr(0, separator));
                const auto value = Trim(line.substr(separator + 1));
                if (value.empty())
                {
                    if (error)
                        *error = "Empty material value in " + path.string() + ":" + std::to_string(lineNumber);
                    return false;
                }

                bool* seen = nullptr;
                if (key == "vertex")
                {
                    seen = &hasVertex;
                    data.VertexShader = directory / value;
                }
                else if (key == "fragment")
                {
                    seen = &hasFragment;
                    data.FragmentShader = directory / value;
                }
                else if (key == "texture")
                {
                    seen = &hasTexture;
                    data.Texture = directory / value;
                }
                else if (key == "tint")
                {
                    seen = &hasTint;
                    if (!ParseTint(value, data.Tint))
                    {
                        if (error)
                            *error = "Tint must contain four finite numbers in " + path.string() + ":" +
                                std::to_string(lineNumber);
                        return false;
                    }
                }
                else
                {
                    if (error)
                        *error = "Unknown material property '" + key + "' in " + path.string() + ":" +
                            std::to_string(lineNumber);
                    return false;
                }

                if (*seen)
                {
                    if (error)
                        *error = "Duplicate material property '" + key + "' in " + path.string();
                    return false;
                }
                *seen = true;
            }

            if (!hasVertex || !hasFragment)
            {
                if (error)
                    *error = "Material file must specify vertex and fragment shader paths: " + path.string();
                return false;
            }
            return true;
        }
    }

    struct Renderer::Impl
    {
        struct Material
        {
            ShaderHandle Shader;
            TextureHandle Texture;
            RenderColor Tint;
            bool OwnsShader = false;
            bool OwnsTexture = false;
        };

        GraphicsDevice Device;
        ShaderHandle ShadowShader;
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

    bool Renderer::CreateRenderTarget(
        int width, int height, RenderTargetHandle& target, std::string* error)
    {
        return IsReady() && m_Impl->Device.CreateRenderTarget(width, height, target, error);
    }

    bool Renderer::ResizeRenderTarget(
        RenderTargetHandle target, int width, int height, std::string* error)
    {
        return IsReady() && m_Impl->Device.ResizeRenderTarget(target, width, height, error);
    }

    void Renderer::DestroyRenderTarget(RenderTargetHandle target) noexcept
    {
        if (IsReady())
            m_Impl->Device.DestroyRenderTarget(target);
    }

    bool Renderer::HasRenderTarget(RenderTargetHandle target) const noexcept
    {
        return IsReady() && m_Impl->Device.HasRenderTarget(target);
    }

    bool Renderer::BeginRenderTarget(RenderTargetHandle target, RenderColor clearColor) noexcept
    {
        return IsReady() && m_Impl->Device.BeginRenderTarget(target, clearColor);
    }

    bool Renderer::EndRenderTarget() noexcept
    {
        return IsReady() && m_Impl->Device.EndRenderTarget();
    }

    bool Renderer::GetRenderTargetView(RenderTargetHandle target, RenderTargetView& view) const noexcept
    {
        return IsReady() && m_Impl->Device.GetRenderTargetView(target, view);
    }

    bool Renderer::CreateShadowMap(int width, int height, RenderTargetHandle& target, std::string* error)
    {
        target = {};
        if (!IsReady())
        {
            if (error)
                *error = "Shadow maps require an initialized Renderer.";
            return false;
        }
        if (!m_Impl->ShadowShader)
        {
            constexpr std::string_view vertex = R"glsl(
#version 330 core
layout(location = 0) in vec3 a_Position;
uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;
void main() { gl_Position = u_Projection * u_View * u_Model * vec4(a_Position, 1.0); }
)glsl";
            constexpr std::string_view fragment = R"glsl(
#version 330 core
void main() {}
)glsl";
            if (!m_Impl->Device.CreateShader(vertex, fragment, m_Impl->ShadowShader, error))
                return false;
        }
        return m_Impl->Device.CreateShadowMap(width, height, target, error);
    }

    bool Renderer::GetShadowMapView(RenderTargetHandle target, RenderTargetView& view) const noexcept
    {
        return IsReady() && m_Impl->Device.GetShadowMapView(target, view);
    }

    bool Renderer::DrawDirectionalShadows(
        RenderTargetHandle target, const Scene& scene,
        const Math::Matrix4& lightView, const Math::Matrix4& lightProjection) noexcept
    {
        RenderTargetView view;
        if (!GetShadowMapView(target, view) || !m_Impl->ShadowShader ||
            !m_Impl->Device.BeginRenderTarget(target, {}))
            return false;
        bool succeeded = true;
        scene.GetRegistry().Each<Transform, MeshRenderer>(
            [&](Entity entity, const Transform&, const MeshRenderer& mesh) {
                if (!mesh.Visible || !mesh.CastShadows || !m_Impl->Device.HasMesh(mesh.Mesh))
                    return;
                if (!m_Impl->Device.DrawMesh(mesh.Mesh, m_Impl->ShadowShader, {}, {},
                        scene.GetWorldTransform(entity), lightView, lightProjection, DrawState{}))
                    succeeded = false;
            });
        const bool ended = m_Impl->Device.EndRenderTarget();
        return succeeded && ended;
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

    bool Renderer::UpdateMeshVertices(MeshHandle mesh, std::span<const RenderVertex> vertices) noexcept
    {
        return IsReady() && m_Impl->Device.UpdateMeshVertices(mesh, vertices);
    }

    bool Renderer::GetMeshBounds(MeshHandle mesh, MeshBounds& bounds) const noexcept
    {
        return IsReady() && m_Impl->Device.GetMeshBounds(mesh, bounds);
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

    bool Renderer::CreateShaderFromFiles(
        const std::filesystem::path& vertexFile,
        const std::filesystem::path& fragmentFile,
        ShaderHandle& shader,
        std::string* error)
    {
        shader = {};
        std::string vertexSource;
        std::string fragmentSource;
        if (!ReadTextFile(vertexFile, vertexSource, error) ||
            !ReadTextFile(fragmentFile, fragmentSource, error))
            return false;
        return CreateShader(vertexSource, fragmentSource, shader, error);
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

    bool Renderer::CreateTextureFromFile(
        const std::filesystem::path& imageFile,
        TextureHandle& texture,
        std::string* error)
    {
        texture = {};
        if (error)
            error->clear();
        const std::string imagePath = imageFile.string();
        int width = 0;
        int height = 0;
        stbi_set_flip_vertically_on_load_thread(1);
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
            stbi_load(imagePath.c_str(), &width, &height, nullptr, 4), stbi_image_free);
        stbi_set_flip_vertically_on_load_thread(0);
        if (!pixels)
        {
            if (error)
            {
                const char* reason = stbi_failure_reason();
                *error = "Could not decode image '" + imagePath + "': " +
                    (reason ? reason : "unknown image format");
            }
            return false;
        }
        const auto pixelWidth = static_cast<std::size_t>(width);
        const auto pixelHeight = static_cast<std::size_t>(height);
        if (width <= 0 || height <= 0 ||
            pixelWidth > std::numeric_limits<std::size_t>::max() / pixelHeight / 4)
        {
            if (error)
                *error = "Decoded image dimensions are invalid or too large: " + imagePath;
            return false;
        }
        const auto byteCount = pixelWidth * pixelHeight * 4;
        const std::span<const std::uint8_t> rgbaPixels(
            reinterpret_cast<const std::uint8_t*>(pixels.get()), byteCount);
        if (!IsReady())
        {
            if (error)
                *error = "Renderer is not initialized.";
            return false;
        }
        return m_Impl->Device.CreateTexture2D(width, height, rgbaPixels, texture, error);
    }

    bool Renderer::CreateTexture(
        int width,
        int height,
        std::span<const std::uint8_t> rgbaPixels,
        TextureHandle& texture,
        std::string* error)
    {
        texture = {};
        if (error)
            error->clear();
        if (!IsReady())
        {
            if (error)
                *error = "Renderer is not initialized.";
            return false;
        }
        return m_Impl->Device.CreateTexture2D(width, height, rgbaPixels, texture, error);
    }

    bool Renderer::GetTextureView(TextureHandle texture, TextureView& view) const noexcept
    {
        view = {};
        return IsReady() && m_Impl->Device.GetTextureView(texture, view);
    }

    bool Renderer::DestroyTexture(TextureHandle texture, std::string* error)
    {
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->Device.HasTexture(texture))
        {
            if (error)
                *error = "Texture handle is invalid.";
            return false;
        }
        for (const auto& [id, material] : m_Impl->Materials)
        {
            (void)id;
            if (material.Texture == texture)
            {
                if (error)
                    *error = "Cannot destroy a texture while a material still references it.";
                return false;
            }
        }
        m_Impl->Device.DestroyTexture(texture);
        return true;
    }

    bool Renderer::CreateMaterial(
        const MaterialDescription& description,
        MaterialHandle& material,
        std::string* error)
    {
        material = {};
        if (error)
            error->clear();
        if (!IsReady() || !m_Impl->Device.HasShader(description.Shader) ||
            (description.Texture && !m_Impl->Device.HasTexture(description.Texture)))
        {
            if (error)
                *error = "Material references an invalid shader or texture.";
            return false;
        }
        const auto id = NextMaterialId();
        m_Impl->Materials.emplace(id, Impl::Material{
            description.Shader, description.Texture, description.Tint, false, false});
        material.Value = id;
        return true;
    }

    bool Renderer::CreateMaterialFromFile(
        const std::filesystem::path& materialFile,
        MaterialHandle& material,
        std::string* error)
    {
        material = {};
        if (error)
            error->clear();
        MaterialFileData data;
        if (!ReadMaterialFile(materialFile, data, error))
            return false;

        ShaderHandle shader;
        if (!CreateShaderFromFiles(data.VertexShader, data.FragmentShader, shader, error))
            return false;

        TextureHandle texture;
        if (!data.Texture.empty() && !CreateTextureFromFile(data.Texture, texture, error))
        {
            (void)DestroyShader(shader);
            return false;
        }

        if (!CreateMaterial(MaterialDescription{shader, data.Tint, texture}, material, error))
        {
            if (texture)
                (void)DestroyTexture(texture);
            (void)DestroyShader(shader);
            return false;
        }

        auto& created = m_Impl->Materials.at(material.Value);
        created.OwnsShader = true;
        created.OwnsTexture = static_cast<bool>(texture);
        return true;
    }

    void Renderer::DestroyMaterial(MaterialHandle material) noexcept
    {
        if (!m_Impl || !material)
            return;
        const auto found = m_Impl->Materials.find(material.Value);
        if (found == m_Impl->Materials.end())
            return;
        const auto resource = found->second;
        m_Impl->Materials.erase(found);
        if (resource.OwnsTexture)
            m_Impl->Device.DestroyTexture(resource.Texture);
        if (resource.OwnsShader)
            m_Impl->Device.DestroyShader(resource.Shader);
    }

    bool Renderer::DrawMesh(
        MeshHandle mesh,
        MaterialHandle material,
        const Math::Matrix4& model,
        const Math::Matrix4& view,
        const Math::Matrix4& projection) noexcept
    {
        return DrawMesh(mesh, material, model, view, projection, DrawState{});
    }

    bool Renderer::DrawMesh(
        MeshHandle mesh,
        MaterialHandle material,
        const Math::Matrix4& model,
        const Math::Matrix4& view,
        const Math::Matrix4& projection,
        const DrawState& state) noexcept
    {
        return DrawMesh(mesh, material, model, view, projection, state, {});
    }

    bool Renderer::DrawMesh(
        MeshHandle mesh, MaterialHandle material, const Math::Matrix4& model,
        const Math::Matrix4& view, const Math::Matrix4& projection,
        const DrawState& state, const SceneDrawSettings& settings) noexcept
    {
        if (!IsReady() || !m_Impl->Device.HasMesh(mesh) || !material)
            return false;
        const auto found = m_Impl->Materials.find(material.Value);
        if (found == m_Impl->Materials.end())
            return false;
        const auto& resource = found->second;
        return m_Impl->Device.DrawMesh(
            mesh, resource.Shader, resource.Texture, resource.Tint, model, view, projection, state, settings);
    }

    std::size_t Renderer::DrawScene(
        const Scene& scene,
        const Math::Matrix4& view,
        const Math::Matrix4& projection,
        const SceneDrawSettings& settings) noexcept
    {
        if (!IsReady())
            return 0;
        std::size_t drawn = 0;
        const auto& registry = scene.GetRegistry();
        registry.Each<Transform, MeshRenderer>(
            [&](Entity entity, const Transform&, const MeshRenderer& renderer) {
                if (!renderer.Visible || !m_Impl->Device.HasMesh(renderer.Mesh) || !renderer.Material)
                    return;
                const auto found = m_Impl->Materials.find(renderer.Material.Value);
                if (found == m_Impl->Materials.end())
                    return;
                const auto& resource = found->second;
                const Math::Matrix4 model = scene.GetWorldTransform(entity);
                if (m_Impl->Device.DrawMesh(
                        renderer.Mesh, resource.Shader, resource.Texture, resource.Tint,
                        model, view, projection, DrawState{}, settings))
                    ++drawn;
            });
        return drawn;
    }

    bool Renderer::EndFrame() noexcept
    {
        return IsReady() && m_Impl->Device.Present();
    }
}
