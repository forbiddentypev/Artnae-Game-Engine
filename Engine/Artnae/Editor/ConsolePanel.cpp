#include "ConsolePanel.h"
#include "Editor.h"
#include "EditorDock.h"

#include <imgui.h>

#include <string>

namespace Artnae::Editor
{
    void ConsolePanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (ImGui::Button("Clear") && context.ConsoleMessages)
            context.ConsoleMessages->clear();
        ImGui::Separator();

        if (context.BuildDiagnostics && !context.BuildDiagnostics->empty())
        {
            if (ImGui::CollapsingHeader("Build Diagnostics", ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::BeginChild("DiagnosticsList", ImVec2(0.0f, 110.0f), ImGuiChildFlags_Borders);
                for (std::size_t i = 0; i < context.BuildDiagnostics->size(); ++i)
                {
                    const Scripting::BuildDiagnostic& diag = (*context.BuildDiagnostics)[i];
                    const bool isError = diag.Severity.find("error") != std::string::npos;
                    const ImVec4 color = isError
                        ? ImVec4(0.95f, 0.42f, 0.38f, 1.0f)
                        : ImVec4(0.94f, 0.74f, 0.35f, 1.0f);
                    const std::string label = "[" + diag.Severity + "] " + diag.File + ":" +
                        std::to_string(diag.Line) + ":" + std::to_string(diag.Column) + " - " + diag.Message;
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::PushStyleColor(ImGuiCol_Text, color);
                    if (ImGui::Selectable(label.c_str()) && context.Owner && !diag.File.empty())
                    {
                        std::string error;
                        if (!context.Owner->OpenSourceAtLocation(
                                diag.File, diag.Line, diag.Column, &error) &&
                            context.ConsoleMessages && !error.empty())
                        {
                            context.ConsoleMessages->push_back(error);
                        }
                    }
                    ImGui::PopStyleColor();
                    ImGui::PopID();
                }
                ImGui::EndChild();
            }
        }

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
