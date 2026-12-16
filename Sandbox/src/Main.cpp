#include <Artnae/Engine.h>

namespace
{
    struct Position
    {
        float X = 0.0f;
        float Y = 0.0f;
    };

    struct Velocity
    {
        float X = 1.0f;
        float Y = 0.0f;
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
            m_Entity = m_Registry.Create();
            m_Registry.Emplace<Position>(m_Entity);
            m_Registry.Emplace<Velocity>(m_Entity);
        }

    protected:
        void OnUpdate(Artnae::TimeStep deltaTime) override
        {
            m_Registry.Each<Position, Velocity>([deltaTime](Artnae::Entity, Position& position, Velocity& velocity) {
                position.X += velocity.X * deltaTime.GetSeconds();
                position.Y += velocity.Y * deltaTime.GetSeconds();
            });

            if (GetInput().WasKeyPressedThisFrame(Artnae::KeyCode::Escape))
            {
                m_Registry.Destroy(m_Entity);
                Close();
            }
        }

    private:
        Artnae::Registry m_Registry;
        Artnae::Entity m_Entity;
    };
}

int main()
{
    SandboxApplication application;
    return application.Run() ? 0 : 1;
}

