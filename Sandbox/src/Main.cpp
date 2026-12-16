#include <Artnae/Engine.h>

#include <array>
#include <cmath>
#include <cstdint>

namespace
{
    constexpr std::string_view VertexShader = R"glsl(#version 330 core
layout (location = 0) in vec3 a_Position;
layout (location = 1) in vec4 a_Color;
uniform mat4 u_Model;
uniform mat4 u_View;
uniform mat4 u_Projection;
out vec4 v_Color;
void main()
{
    v_Color = a_Color;
    gl_Position = u_Projection * u_View * u_Model * vec4(a_Position, 1.0);
}
)glsl";

    constexpr std::string_view FragmentShader = R"glsl(#version 330 core
in vec4 v_Color;
uniform vec4 u_Tint;
out vec4 FragColor;
void main()
{
    FragColor = v_Color * u_Tint;
}
)glsl";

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
        void OnShutdown() noexcept override
        {
            m_Renderer.DestroyMaterial(m_Material);
            m_Renderer.DestroyMesh(m_Mesh);
            if (m_Shader)
                (void)m_Renderer.DestroyShader(m_Shader);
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

            if (!m_Renderer.EndFrame())
                Close();

            if (GetInputMapping().WasActionPressedThisFrame(GetInput(), "Exit"))
            {
                m_Scene.DestroyEntity(m_Entity);
                Close();
            }
        }

    private:
        bool CreateResources(std::string& error)
        {
            constexpr std::array<Artnae::RenderVertex, 8> vertices = {{
                {{-0.7f, -0.7f, -0.7f}, {0.95f, 0.22f, 0.25f, 1.0f}},
                {{ 0.7f, -0.7f, -0.7f}, {0.96f, 0.62f, 0.18f, 1.0f}},
                {{ 0.7f,  0.7f, -0.7f}, {0.96f, 0.84f, 0.26f, 1.0f}},
                {{-0.7f,  0.7f, -0.7f}, {0.30f, 0.78f, 0.42f, 1.0f}},
                {{-0.7f, -0.7f,  0.7f}, {0.15f, 0.65f, 0.92f, 1.0f}},
                {{ 0.7f, -0.7f,  0.7f}, {0.40f, 0.35f, 0.90f, 1.0f}},
                {{ 0.7f,  0.7f,  0.7f}, {0.82f, 0.35f, 0.78f, 1.0f}},
                {{-0.7f,  0.7f,  0.7f}, {0.20f, 0.82f, 0.78f, 1.0f}}
            }};
            constexpr std::array<std::uint32_t, 36> indices = {
                0, 2, 1, 0, 3, 2,
                4, 5, 6, 4, 6, 7,
                0, 1, 5, 0, 5, 4,
                2, 3, 7, 2, 7, 6,
                0, 4, 7, 0, 7, 3,
                1, 2, 6, 1, 6, 5
            };

            if (!m_Renderer.CreateMesh(vertices, indices, m_Mesh, &error))
                return false;
            if (!m_Renderer.CreateShader(VertexShader, FragmentShader, m_Shader, &error))
                return false;
            if (!m_Renderer.CreateMaterial(m_Shader, {1.0f, 1.0f, 1.0f, 1.0f}, m_Material, &error))
                return false;
            return true;
        }

        Artnae::Renderer m_Renderer;
        Artnae::MeshHandle m_Mesh;
        Artnae::ShaderHandle m_Shader;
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

