#pragma once

#include "EditorPanel.h"

namespace Mofai::Editor
{
    class GamePanel final : public EditorPanel
    {
    public:
        GamePanel() : EditorPanel("Game") {}
        [[nodiscard]] PanelSize MeasureContent() const;
        void Render(PanelContext& context) override;
    };
}
