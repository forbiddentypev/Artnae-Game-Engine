#include <Artnae/Engine.h>

namespace
{
    struct Velocity
    {
        Artnae::Math::Vector3 Value{1.0f, 0.0f, 0.0f};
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
            m_Entity = m_Scene.CreateEntity();
            m_Scene.GetRegistry().Emplace<Velocity>(m_Entity);
        }

    protected:
        void OnUpdate(Artnae::TimeStep deltaTime) override
        {
            m_Scene.GetRegistry().Each<Artnae::Transform, Velocity>(
                [deltaTime](Artnae::Entity, Artnae::Transform& transform, Velocity& velocity) {
                    transform.Position += velocity.Value * deltaTime.GetSeconds();
                });

            if (GetInputMapping().WasActionPressedThisFrame(GetInput(), "Exit"))
            {
                m_Scene.DestroyEntity(m_Entity);
                Close();
            }
        }

    private:
        Artnae::Scene m_Scene;
        Artnae::Entity m_Entity;
    };
}

int main()
{
    SandboxApplication application;
    return application.Run() ? 0 : 1;
}

