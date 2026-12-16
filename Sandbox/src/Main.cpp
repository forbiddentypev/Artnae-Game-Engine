#include <Artnae/Engine.h>

#include <array>
#include <cmath>
#include <cstdint>

namespace
{
    struct Velocity
    {
        float AngularSpeed = 0.8f;
    };

    class SandboxApplication final : public Artnae::Application
    {
    public:
        SandboxApplication()
            : Application(Artnae::WindowProperties{
                .Title = "Artnae Sandbox",
                .Width = 1280,
                .Height = 720,
                .Resizable = true,
                .OpenGL = true
            })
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
            m_UI.Shutdown();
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
                if (!m_Editor.SetProjectRoot(ARTNAE_SANDBOX_ASSET_DIR, &error))
                {
                    ARTNAE_CORE_ERROR("Failed to index Sandbox assets: {}", error);
                    Close();
                    return;
                }
                if (!m_UI.Initialize(GetWindow(), {}, &error))
                {
                    ARTNAE_CORE_ERROR("Failed to initialize UI: {}", error);
                    Close();
                    return;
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

            int outputWidth = 0;
            int outputHeight = 0;
            if (m_Renderer.GetOutputSize(outputWidth, outputHeight) && outputWidth > 0 && outputHeight > 0)
            {
                m_Camera.SetAspectRatio(static_cast<float>(outputWidth) / static_cast<float>(outputHeight));
                const auto& transform = registry.Get<Artnae::Transform>(m_Entity);
                if (!m_Renderer.DrawMesh(
                    m_Mesh, m_Material, transform.GetMatrix(), m_Camera.GetViewMatrix(m_CameraTransform),
                    m_Camera.GetProjectionMatrix()))
                {
                    Close();
                    return;
                }
            }

            m_Editor.Render(m_UI);
            if (!m_UI.EndFrame())
                Close();
            if (!m_Renderer.EndFrame())
                Close();
            if (GetInputMapping().WasActionPressedThisFrame(GetInput(), "Exit") && !m_UI.WantCaptureKeyboard())
            {
                m_Scene.DestroyEntity(m_Entity);
                Close();
            }
        }

    private:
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
            return true;
        }

        Artnae::Renderer m_Renderer;
        Artnae::UI::ImGuiLayer m_UI;
        Artnae::Editor::Editor m_Editor;
        Artnae::MeshHandle m_Mesh;
        Artnae::MaterialHandle m_Material;
        Artnae::Camera m_Camera;
        Artnae::Transform m_CameraTransform;
        Artnae::Scene m_Scene;
        Artnae::Entity m_Entity;
    };
}

int main()
{
    SandboxApplication application;
    return application.Run() ? 0 : 1;
}

