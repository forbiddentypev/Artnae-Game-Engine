#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class ViewportPanel final : public EditorPanel
    {
    public:
        ViewportPanel() : EditorPanel("Viewport") {}
        void Render(PanelContext& context) override;
    };
}
