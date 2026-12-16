#include <Artnae/Engine.h>

namespace
{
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
        }

    protected:
        void OnUpdate(Artnae::TimeStep) override
        {
            if (GetInput().WasKeyPressedThisFrame(Artnae::KeyCode::Escape))
                Close();
        }
    };
}

int main()
{
    SandboxApplication application;
    return application.Run() ? 0 : 1;
}

