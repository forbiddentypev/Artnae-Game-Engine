#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class InspectorPanel final : public EditorPanel
    {
    public:
        InspectorPanel() : EditorPanel("Inspector") {}
        void Render(PanelContext& context) override;
    };
}
