#include <Artnae/Engine.h>

namespace
{
    struct Velocity
    {
        Artnae::Math::Vector3 Value{0.3f, 0.0f, 0.0f};
    };

    class SandboxApplication final : public Artnae::Application
    {
    public:
        SandboxApplication()
            : Application(Artnae::WindowProperties{
                .Title = "Artnae Sandbox",
                .Width = 1280,
                .Height = 720,
                .Resizable = true
            })
        {
            GetInputMapping().BindKey("Exit", Artnae::KeyCode::Escape);
            m_CameraTransform.Position = {0.0f, 0.0f, 3.0f};
            m_Camera.SetPerspective(45.0f, 16.0f / 9.0f, 0.1f, 100.0f);
            m_Entity = m_Scene.CreateEntity();
            m_Scene.GetRegistry().Emplace<Velocity>(m_Entity);
        }

    protected:
        void OnShutdown() noexcept override
        {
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
            }

            auto& registry = m_Scene.GetRegistry();
            registry.Each<Artnae::Transform, Velocity>(
                [deltaTime](Artnae::Entity, Artnae::Transform& transform, Velocity& velocity) {
                    transform.Position += velocity.Value * deltaTime.GetSeconds();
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
                const auto viewProjection = m_Camera.GetProjectionMatrix() *
                    m_Camera.GetViewMatrix(m_CameraTransform);
                const auto modelViewProjection = viewProjection * transform.GetMatrix();
                const std::array<Artnae::Math::Vector3, 3> vertices = {
                    Artnae::Math::Vector3{-0.6f, -0.5f, 0.0f},
                    Artnae::Math::Vector3{0.6f, -0.5f, 0.0f},
                    Artnae::Math::Vector3{0.0f, 0.65f, 0.0f}
                };
                std::array<Artnae::Math::Vector2, 3> screenPoints{};
                bool visible = true;
                for (std::size_t index = 0; index < vertices.size(); ++index)
                {
                    const auto clip = modelViewProjection * Artnae::Math::Vector4{vertices[index], 1.0f};
                    if (clip.w <= 0.0f)
                    {
                        visible = false;
                        break;
                    }

                    const float normalizedX = clip.x / clip.w;
                    const float normalizedY = clip.y / clip.w;
                    screenPoints[index] = {
                        (normalizedX * 0.5f + 0.5f) * static_cast<float>(outputWidth),
                        (0.5f - normalizedY * 0.5f) * static_cast<float>(outputHeight)
                    };
                }

                if (visible && !m_Renderer.DrawTriangle(screenPoints, {0.18f, 0.78f, 0.96f, 1.0f}))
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
        Artnae::Renderer m_Renderer;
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

