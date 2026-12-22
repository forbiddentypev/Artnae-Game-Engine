#include "ProjectSettingsPanel.h"
#include "EditorDock.h"

#include <imgui.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace Mofai::Editor
{
    namespace
    {
        void AppendWarnings(
            const std::vector<std::string>& warnings,
            std::vector<std::string>* consoleMessages)
        {
            if (!consoleMessages)
                return;
            for (const std::string& warning : warnings)
            {
                if (std::find(consoleMessages->begin(), consoleMessages->end(), warning) ==
                    consoleMessages->end())
                {
                    consoleMessages->push_back(warning);
                }
            }
        }
    }

    void ProjectSettingsPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.Assets || !context.Assets->IsInitialized())
        {
            ImGui::TextUnformatted("No active project asset registry.");
            ImGui::End();
            return;
        }

        AssetRegistry& registry = *context.Assets;
        const Project* project = context.ActiveProject;

        if (project)
        {
            const ProjectSettings& settings = project->GetSettings();
            ImGui::Text("Project: %s", settings.Name.c_str());
            ImGui::Text("Version: %s", settings.Version.c_str());
            ImGui::Text("Project ID: %s", settings.Id.ToString().c_str());
            ImGui::TextUnformatted("Project file:");
            ImGui::TextWrapped("%s", project->GetProjectFilePath().string().c_str());
            ImGui::TextUnformatted("Asset root:");
            ImGui::TextWrapped("%s", project->GetRoot().string().c_str());
            ImGui::Text("Startup scene: %s",
                settings.StartupScene.empty() ? "(not set)" : settings.StartupScene.generic_string().c_str());
            ImGui::TextUnformatted("Asset database:");
            ImGui::TextWrapped("%s", project->GetDatabasePath().string().c_str());

            std::error_code filesystemError;
            const bool databaseExists = std::filesystem::is_regular_file(project->GetDatabasePath(), filesystemError);
            ImGui::Text("Database state: %s",
                registry.IsDirty() ? "modified (unsaved)" : "up to date");
            ImGui::Text("Database file: %s", databaseExists && !filesystemError ? "present" : "missing");
        }
        else
        {
            ImGui::TextUnformatted("Transient asset root mode (no .mofai project file).");
            ImGui::TextUnformatted("Asset root:");
            ImGui::TextWrapped("%s", registry.GetRoot().string().c_str());
            ImGui::TextDisabled("Transient scans stay in memory and are not written to .mofai.");
        }

        ImGui::Text("Indexed assets: %zu", registry.GetRecords().size());
        if (ImGui::Button("Rescan Assets"))
        {
            std::string error;
            if (!registry.Scan(&error))
            {
                if (context.ConsoleMessages)
                    context.ConsoleMessages->push_back("Asset scan failed: " + error);
            }
            else
            {
                bool saved = true;
                if (project && registry.IsDirty())
                {
                    std::string saveError;
                    if (!registry.Save(&saveError))
                    {
                        saved = false;
                        if (context.ConsoleMessages)
                            context.ConsoleMessages->push_back("Asset database save failed: " + saveError);
                    }
                }
                if (saved && context.ConsoleMessages)
                {
                    context.ConsoleMessages->push_back("Asset scan completed. Indexed assets: " +
                        std::to_string(registry.GetRecords().size()));
                }
                const std::vector<std::string> warnings = project
                    ? project->GetWarnings()
                    : registry.GetWarnings();
                AppendWarnings(warnings, context.ConsoleMessages);
            }
        }

        const std::vector<std::string> warnings = project
            ? project->GetWarnings()
            : registry.GetWarnings();
        if (!warnings.empty())
        {
            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.94f, 0.74f, 0.35f, 1.0f), "Warnings (%zu)", warnings.size());
            for (const std::string& warning : warnings)
                ImGui::TextWrapped("- %s", warning.c_str());
        }
        ImGui::End();
    }
}
