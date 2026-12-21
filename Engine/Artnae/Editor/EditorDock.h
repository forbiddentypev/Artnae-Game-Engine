#pragma once

#include "EditorPanel.h"

#include <imgui.h>

namespace Artnae::Editor
{
    // Call immediately before a panel's ImGui::Begin. A pending redock request caused by
    // closing and re-opening the panel returns it to its dock and brings it to the front tab.
    inline void ApplyPanelRedock(EditorPanel& panel)
    {
        if (!panel.ConsumePanelRedockRequest())
            return;
        if (const unsigned int dockId = panel.GetPanelDockId(); dockId != 0)
            ImGui::SetNextWindowDockID(dockId, ImGuiCond_Always);
        ImGui::SetNextWindowFocus();
    }
}
