#pragma once

#include "EditorPanel.h"

namespace Artnae::Editor
{
    class ProjectSettingsPanel final : public EditorPanel
    {
    public:
        ProjectSettingsPanel() : EditorPanel("Project Settings") {}
        void Render(PanelContext& context) override;
    };
}
