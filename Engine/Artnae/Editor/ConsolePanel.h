#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class ConsolePanel final : public EditorPanel
    {
    public:
        ConsolePanel() : EditorPanel("Console") {}
        void Render(PanelContext& context) override;
    };
}
