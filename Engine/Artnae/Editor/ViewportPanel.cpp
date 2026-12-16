#include "ViewportPanel.h"

#include <imgui.h>

namespace Artnae::Editor
{
    void ViewportPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName(), nullptr, ImGuiWindowFlags_NoBackground))
        {
            ImGui::End();
            return;
        }

        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImGui::Text("Viewport: %.0f x %.0f", available.x, available.y);
        ImGui::Text("Scene entities: %zu", context.ActiveScene ? context.ActiveScene->GetEntities().size() : 0);
        ImGui::TextUnformatted("The current renderer draws to the application framebuffer.");
        ImGui::TextUnformatted("A renderer-owned viewport target can be connected here later.");
        ImGui::End();
    }
}
