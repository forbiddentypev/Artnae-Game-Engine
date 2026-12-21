#include "GamePanel.h"
#include "EditorDock.h"

#include <imgui.h>

namespace Artnae::Editor
{
    PanelSize GamePanel::MeasureContent() const
    {
        if (!IsOpen())
            return {};
        ApplyPanelRedock(const_cast<GamePanel&>(*this));
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return {};
        }
        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImGui::End();
        return {available.x, available.y};
    }

    void GamePanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        const ImVec2 available = ImGui::GetContentRegionAvail();
        if (context.GameImage && available.x > 0.0f && available.y > 0.0f)
        {
            const auto texture = static_cast<ImTextureID>(context.GameImage.Texture);
            ImGui::Image(ImTextureRef{texture}, available, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
        else
            ImGui::TextUnformatted("Game camera render target unavailable.");
        ImGui::End();
    }
}
