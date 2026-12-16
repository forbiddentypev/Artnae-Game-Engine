#include "ConsolePanel.h"

#include <imgui.h>

namespace Artnae::Editor
{
    void ConsolePanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (ImGui::Button("Clear") && context.ConsoleMessages)
            context.ConsoleMessages->clear();
        ImGui::Separator();
        ImGui::BeginChild("ConsoleOutput", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders);
        if (context.ConsoleMessages)
        {
            for (const std::string& message : *context.ConsoleMessages)
                ImGui::TextUnformatted(message.c_str());
        }
        ImGui::EndChild();
        ImGui::End();
    }
}
