#pragma once

#include "EditorPanel.h"

namespace Mofai::Editor
{
    class ProjectSettingsPanel final : public EditorPanel
    {
    public:
        ProjectSettingsPanel() : EditorPanel("Project Settings") {}
        void Render(PanelContext& context) override;
    };
}
