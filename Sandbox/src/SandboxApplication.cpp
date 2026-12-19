#include <Artnae/Engine.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace
{
    struct Velocity
    {
        float AngularSpeed = 0.8f;
    };

    class SandboxApplication final : public Artnae::Application
    {
    public:
        explicit SandboxApplication(std::filesystem::path startupProjectFile = {})
            : Application(Artnae::WindowProperties{
                .Title = "Artnae Sandbox",
                .Width = 1280,
                .Height = 720,
                .Resizable = true,
                .OpenGL = true
            }),
              m_StartupProjectFile(std::move(startupProjectFile))
        {
            GetInputMapping().BindKey("Exit", Artnae::KeyCode::Escape);
            m_CameraTransform.Position = {0.0f, 0.0f, 3.5f};
            m_Camera.SetPerspective(45.0f, 16.0f / 9.0f, 0.1f, 100.0f);
            m_Entity = m_Scene.CreateEntity();
            m_Scene.GetRegistry().Emplace<Velocity>(m_Entity);
        }

    protected:
        bool OnNativeEvent(const Artnae::NativeWindowEvent& event) override
        {
            return m_UI.ProcessEvent(event);
        }

        void OnShutdown() noexcept override
        {
            m_Editor.ShutdownViewportRenderer(m_Renderer);
            m_UI.Shutdown();
            m_Renderer.DestroyRenderTarget(m_GameTarget);
            m_Renderer.DestroyRenderTarget(m_ViewportTarget);
            m_Renderer.DestroyMaterial(m_Material);
            m_Renderer.DestroyMesh(m_Mesh);
            m_Renderer.Destroy();
        }

        void OnUpdate(Artnae::TimeStep deltaTime) override
        {
            if (!m_Renderer.IsReady())
            {
                std::string error;
                if (!m_Renderer.Create(GetWindow(), &error))
                {
                    ARTNAE_CORE_ERROR("Failed to initialize renderer: {}", error);
                    Close();
                    return;
                }
                if (!CreateResources(error))
                {
                    ARTNAE_CORE_ERROR("Failed to create Sandbox render resources: {}", error);
                    Close();
                    return;
                }
                m_Editor.SetActiveScene(&m_Scene);
                m_Editor.SetNativeWindowHandle(GetWindow().GetNativeHandle());
                if (!m_UI.Initialize(GetWindow(), {}, &error))
                {
                    ARTNAE_CORE_ERROR("Failed to initialize UI: {}", error);
                    Close();
                    return;
                }
                if (!m_Editor.InitializeViewportRenderer(m_Renderer, &error))
                {
                    ARTNAE_CORE_ERROR("Failed to initialize viewport renderer: {}", error);
                    if (!m_Editor.IsViewportRendererInitialized())
                    {
                        Close();
                        return;
                    }
                }
                if (!m_Editor.SetLayoutFile(Artnae::Editor::Editor::GetDefaultLayoutFilePath(), &error))
                {
                    ARTNAE_CORE_ERROR("Failed to configure editor layout persistence: {}", error);
                    Close();
                    return;
                }
                if (!m_StartupProjectFile.empty())
                {
                    std::string projectError;
                    if (!m_Editor.OpenProject(m_StartupProjectFile, &projectError))
                    {
                        ARTNAE_CORE_ERROR("Failed to open project '{}': {}",
                            m_StartupProjectFile.string(), projectError);
                        m_Editor.AddConsoleMessage("Failed to open project: " + projectError);
                        m_Editor.GetProjectHub().SetOpenProjectPath(m_StartupProjectFile);
                        m_Editor.ShowProjectHub(true);
                    }
                    else
                    {
                        m_Editor.ShowProjectHub(false);
                    }
                }
                else
                {
                    m_Editor.ShowProjectHub(true);
                }
            }

            if (!m_UI.BeginFrame())
            {
                Close();
                return;
            }

            auto& registry = m_Scene.GetRegistry();
            registry.Each<Artnae::Transform, Velocity>(
                [deltaTime](Artnae::Entity, Artnae::Transform& transform, Velocity& velocity) {
                    const float halfAngle = velocity.AngularSpeed * deltaTime.GetSeconds() * 0.5f;
                    const Artnae::Math::Quaternion rotationStep{
                        std::cos(halfAngle),
                        std::sin(halfAngle) * 0.35f,
                        std::sin(halfAngle),
                        std::sin(halfAngle) * 0.2f
                    };
                    transform.Rotation = glm::normalize(rotationStep * transform.Rotation);
                });

            if (!m_Renderer.BeginFrame({0.035f, 0.055f, 0.09f, 1.0f}))
            {
                Close();
                return;
            }

            m_Editor.PrepareFrame(m_UI);

            Artnae::RenderTargetView gameImage;
            Artnae::RenderTargetView viewportImage;
            const std::pair<int, int> gameSize = m_Editor.GetGameRenderSize();
            const std::pair<int, int> viewportSize = m_Editor.GetViewportRenderSize();
            if (!EnsureRenderTarget(m_GameTarget, gameSize, gameImage) ||
                !EnsureRenderTarget(m_ViewportTarget, viewportSize, viewportImage))
            {
                Close();
                return;
            }

            m_Editor.Render(m_UI, viewportImage, gameImage, deltaTime.GetSeconds());

            if (!RenderViewportTarget(viewportSize) || !RenderGameTarget(gameSize))
            {
                Close();
                return;
            }

            if (!m_UI.EndFrame())
                Close();
            if (!m_Renderer.EndFrame())
                Close();
            if (GetInputMapping().WasActionPressedThisFrame(GetInput(), "Exit") &&
                !m_UI.WantCaptureKeyboard() &&
                !m_Editor.WasViewportEscapeConsumed())
            {
                m_Scene.DestroyEntity(m_Entity);
                Close();
            }
        }

    private:
        bool EnsureRenderTarget(
            Artnae::RenderTargetHandle& target,
            std::pair<int, int> dimensions,
            Artnae::RenderTargetView& image)
        {
            image = {};
            if (dimensions.first <= 0 || dimensions.second <= 0)
                return true;

            std::string error;
            if (!target)
            {
                if (!m_Renderer.CreateRenderTarget(dimensions.first, dimensions.second, target, &error))
                {
                    ARTNAE_CORE_ERROR("Failed to create editor render target: {}", error);
                    return false;
                }
            }
            else
            {
                Artnae::RenderTargetView current;
                if (!m_Renderer.GetRenderTargetView(target, current) ||
                    current.Width != dimensions.first || current.Height != dimensions.second)
                {
                    if (!m_Renderer.ResizeRenderTarget(target, dimensions.first, dimensions.second, &error))
                    {
                        ARTNAE_CORE_ERROR("Failed to resize editor render target: {}", error);
                        return false;
                    }
                }
            }

            if (!m_Renderer.GetRenderTargetView(target, image))
            {
                ARTNAE_CORE_ERROR("Failed to obtain editor render target view.");
                return false;
            }
            return true;
        }

        bool RenderViewportTarget(std::pair<int, int> dimensions)
        {
            if (dimensions.first <= 0 || dimensions.second <= 0)
                return true;

            std::string error;
            if (!m_Editor.RenderViewport(m_Renderer, m_ViewportTarget, &error))
            {
                ARTNAE_CORE_ERROR("Failed to render editor viewport: {}", error);
                return false;
            }
            return true;
        }

        bool RenderGameTarget(std::pair<int, int> dimensions)
        {
            if (dimensions.first <= 0 || dimensions.second <= 0)
                return true;

            m_Camera.SetAspectRatio(static_cast<float>(dimensions.first) / static_cast<float>(dimensions.second));
            if (!m_Renderer.BeginRenderTarget(m_GameTarget, {0.035f, 0.055f, 0.09f, 1.0f}))
                return false;
            const auto view = m_Camera.GetViewMatrix(m_CameraTransform);
            const auto projection = m_Camera.GetProjectionMatrix();
            const std::size_t drawn = m_Renderer.DrawScene(m_Scene, view, projection);
            const bool endSucceeded = m_Renderer.EndRenderTarget();
            if (drawn == 0 || !endSucceeded)
                return false;
            return true;
        }

        bool CreateResources(std::string& error)
        {
            constexpr Artnae::RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
            constexpr std::array<Artnae::RenderVertex, 24> vertices = {{
                // Front
                {{-0.7f, -0.7f,  0.7f}, white, {0.0f, 0.0f}},
                {{ 0.7f, -0.7f,  0.7f}, white, {1.0f, 0.0f}},
                {{ 0.7f,  0.7f,  0.7f}, white, {1.0f, 1.0f}},
                {{-0.7f,  0.7f,  0.7f}, white, {0.0f, 1.0f}},
                // Back
                {{ 0.7f, -0.7f, -0.7f}, white, {0.0f, 0.0f}},
                {{-0.7f, -0.7f, -0.7f}, white, {1.0f, 0.0f}},
                {{-0.7f,  0.7f, -0.7f}, white, {1.0f, 1.0f}},
                {{ 0.7f,  0.7f, -0.7f}, white, {0.0f, 1.0f}},
                // Left
                {{-0.7f, -0.7f, -0.7f}, white, {0.0f, 0.0f}},
                {{-0.7f, -0.7f,  0.7f}, white, {1.0f, 0.0f}},
                {{-0.7f,  0.7f,  0.7f}, white, {1.0f, 1.0f}},
                {{-0.7f,  0.7f, -0.7f}, white, {0.0f, 1.0f}},
                // Right
                {{ 0.7f, -0.7f,  0.7f}, white, {0.0f, 0.0f}},
                {{ 0.7f, -0.7f, -0.7f}, white, {1.0f, 0.0f}},
                {{ 0.7f,  0.7f, -0.7f}, white, {1.0f, 1.0f}},
                {{ 0.7f,  0.7f,  0.7f}, white, {0.0f, 1.0f}},
                // Top
                {{-0.7f,  0.7f,  0.7f}, white, {0.0f, 0.0f}},
                {{ 0.7f,  0.7f,  0.7f}, white, {1.0f, 0.0f}},
                {{ 0.7f,  0.7f, -0.7f}, white, {1.0f, 1.0f}},
                {{-0.7f,  0.7f, -0.7f}, white, {0.0f, 1.0f}},
                // Bottom
                {{-0.7f, -0.7f, -0.7f}, white, {0.0f, 0.0f}},
                {{ 0.7f, -0.7f, -0.7f}, white, {1.0f, 0.0f}},
                {{ 0.7f, -0.7f,  0.7f}, white, {1.0f, 1.0f}},
                {{-0.7f, -0.7f,  0.7f}, white, {0.0f, 1.0f}}
            }};
            constexpr std::array<std::uint32_t, 36> indices = [] {
                std::array<std::uint32_t, 36> values{};
                for (std::uint32_t face = 0; face < 6; ++face)
                {
                    const std::uint32_t vertex = face * 4;
                    const std::uint32_t index = face * 6;
                    values[index + 0] = vertex + 0;
                    values[index + 1] = vertex + 1;
                    values[index + 2] = vertex + 2;
                    values[index + 3] = vertex + 0;
                    values[index + 4] = vertex + 2;
                    values[index + 5] = vertex + 3;
                }
                return values;
            }();

            if (!m_Renderer.CreateMesh(vertices, indices, m_Mesh, &error))
                return false;
            if (!m_Renderer.CreateMaterialFromFile(
                std::filesystem::path{ARTNAE_SANDBOX_ASSET_DIR} / "materials/checker.artmat",
                m_Material,
                &error))
                return false;
            auto& meshRenderer = m_Scene.GetRegistry().Emplace<Artnae::MeshRenderer>(m_Entity);
            meshRenderer.Mesh = m_Mesh;
            meshRenderer.Material = m_Material;
            return true;
        }

        Artnae::Renderer m_Renderer;
        Artnae::UI::ImGuiLayer m_UI;
        Artnae::Editor::Editor m_Editor;
        std::filesystem::path m_StartupProjectFile;
        Artnae::MeshHandle m_Mesh;
        Artnae::MaterialHandle m_Material;
        Artnae::Camera m_Camera;
        Artnae::Transform m_CameraTransform;
        Artnae::RenderTargetHandle m_GameTarget;
        Artnae::RenderTargetHandle m_ViewportTarget;
        Artnae::Scene m_Scene;
        Artnae::Entity m_Entity;
    };
}
