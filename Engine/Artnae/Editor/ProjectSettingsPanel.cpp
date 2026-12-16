#include "ProjectSettingsPanel.h"

#include <imgui.h>

namespace Artnae::Editor
{
    void ProjectSettingsPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ProjectRoot || !context.Assets)
        {
            ImGui::TextUnformatted("Project services are unavailable.");
            ImGui::End();
            return;
        }

        ImGui::TextUnformatted("Asset root");
        ImGui::TextWrapped("%s", context.ProjectRoot->empty()
            ? "Not configured"
            : context.ProjectRoot->string().c_str());
        ImGui::Text("Indexed files: %zu", context.Assets->GetAssets().size());
        if (!context.ProjectRoot->empty() && ImGui::Button("Rescan Assets"))
        {
            std::string error;
            if (context.Assets->Scan(*context.ProjectRoot, &error))
            {
                if (context.ConsoleMessages)
                    context.ConsoleMessages->push_back("Asset scan completed.");
            }
            else if (context.ConsoleMessages)
                context.ConsoleMessages->push_back("Asset scan failed: " + error);
        }
        ImGui::TextWrapped("Project settings are currently in-memory; project configuration files are not implemented.");
        ImGui::End();
    }
}
