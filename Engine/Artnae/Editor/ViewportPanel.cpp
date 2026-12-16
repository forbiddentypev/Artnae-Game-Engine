#include "ViewportPanel.h"

#include <imgui.h>

namespace Artnae::Editor
{
    PanelSize ViewportPanel::MeasureContent() const
    {
        if (!IsOpen())
            return {};
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return {};
        }
        const ImVec2 available = ImGui::GetContentRegionAvail();
        ImGui::End();
        return {available.x, available.y};
    }

    void ViewportPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            m_ImageHovered = false;
            m_ImageFocused = false;
            return;
        }

        const ImVec2 available = ImGui::GetContentRegionAvail();
        m_ImageSize = {available.x, available.y};
        if (context.ViewportImage && available.x > 0.0f && available.y > 0.0f)
        {
            const auto texture = static_cast<ImTextureID>(context.ViewportImage.Texture);
            ImGui::Image(ImTextureRef{texture}, available, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
            m_ImageHovered = ImGui::IsItemHovered();
            m_ImageFocused = ImGui::IsWindowFocused();
        }
        else
        {
            m_ImageHovered = false;
            m_ImageFocused = ImGui::IsWindowFocused();
            ImGui::TextUnformatted("Scene render target unavailable.");
        }
        ImGui::End();
    }
}
