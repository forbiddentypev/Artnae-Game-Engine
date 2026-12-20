#include <Artnae/Engine.h>

#include <utility>

namespace
{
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
                        m_Editor.GetOrCreateProjectHub().SetOpenProjectPath(m_StartupProjectFile);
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
            {
                // Release the GPU target when its panel is closed or not yet created.
                if (target)
                {
                    m_Renderer.DestroyRenderTarget(target);
                    target = {};
                }
                return true;
            }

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
            // An empty scene still has a valid cleared Game target.
            (void)m_Renderer.DrawScene(m_Scene, view, projection);
            const bool endSucceeded = m_Renderer.EndRenderTarget();
            return endSucceeded;
        }

        Artnae::Renderer m_Renderer;
        Artnae::UI::ImGuiLayer m_UI;
        Artnae::Editor::Editor m_Editor;
        std::filesystem::path m_StartupProjectFile;
        Artnae::Camera m_Camera;
        Artnae::Transform m_CameraTransform;
        Artnae::RenderTargetHandle m_GameTarget;
        Artnae::RenderTargetHandle m_ViewportTarget;
        Artnae::Scene m_Scene;
    };
}
