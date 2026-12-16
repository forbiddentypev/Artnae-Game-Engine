#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class GamePanel final : public EditorPanel
    {
    public:
        GamePanel() : EditorPanel("Game") {}
        [[nodiscard]] PanelSize MeasureContent() const;
        void Render(PanelContext& context) override;
    };
}
