#include "ViewportRenderer.h"

#include "ViewportController.h"

#include <Scene/Scene.h>

namespace Artnae::Editor
{
    bool ViewportRenderer::Initialize(Renderer& renderer, std::string* error)
    {
        if (error)
            error->clear();
        if (!renderer.IsReady())
        {
            if (error)
                *error = "Viewport renderer requires an initialized Renderer.";
            return false;
        }
        m_Initialized = true;
        return true;
    }

    void ViewportRenderer::Shutdown(Renderer& renderer) noexcept
    {
        (void)renderer;
        m_Initialized = false;
    }

    bool ViewportRenderer::Render(
        Renderer& renderer,
        RenderTargetHandle target,
        const Scene* scene,
        const ViewportController& controller,
        std::string* error) noexcept
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            if (error)
                *error = "Viewport renderer is not initialized.";
            return false;
        }
        if (!renderer.IsReady() || !renderer.HasRenderTarget(target))
        {
            if (error)
                *error = "Viewport render target is unavailable.";
            return false;
        }
        if (!renderer.BeginRenderTarget(target, RenderColor{0.035f, 0.055f, 0.09f, 1.0f}))
        {
            if (error)
                *error = "Could not begin the viewport render target.";
            return false;
        }

        if (scene)
        {
            const EditorCamera& camera = controller.GetCamera();
            (void)renderer.DrawScene(
                *scene,
                camera.GetViewMatrix(),
                camera.GetProjectionMatrix());
        }

        if (!renderer.EndRenderTarget())
        {
            if (error)
                *error = "Could not end the viewport render target.";
            return false;
        }
        return true;
    }
}
