#include "ProjectSettingsPanel.h"
#include "Editor.h"
#include "EditorDock.h"

#include <Core/EngineVersion.h>
#include <Project/ProjectLayout.h>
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
        std::string TextFromBuffer(const char* buffer)
        {
            const std::string text = buffer ? buffer : "";
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = text.find_last_not_of(" \t\r\n");
            return text.substr(first, last - first + 1);
        }

        void CopyTextToBuffer(char* buffer, std::size_t size, std::string_view text)
        {
            if (!buffer || size == 0)
                return;
            const std::size_t length = std::min(text.size(), size - 1);
            std::copy_n(text.data(), length, buffer);
            buffer[length] = '\0';
        }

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

        std::filesystem::path PathFromBuffer(const char* buffer)
        {
            std::string text = buffer ? buffer : "";
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = text.find_last_not_of(" \t\r\n");
            text = text.substr(first, last - first + 1);
            return std::filesystem::path{text};
        }
    }

    void ProjectSettingsPanel::CopyToBuffer(
        char* buffer,
        std::size_t size,
        const std::filesystem::path& value)
    {
        if (!buffer || size == 0)
            return;
        const std::string text = value.generic_string();
        const std::size_t length = std::min(text.size(), size - 1);
        std::copy_n(text.data(), length, buffer);
        buffer[length] = '\0';
    }

    void ProjectSettingsPanel::SyncBuffers(const ProjectSettings& settings)
    {
        CopyToBuffer(m_MaterialsDirectory, sizeof(m_MaterialsDirectory), settings.MaterialsDirectory);
        CopyToBuffer(m_ShadersDirectory, sizeof(m_ShadersDirectory), settings.ShadersDirectory);
        CopyToBuffer(m_TexturesDirectory, sizeof(m_TexturesDirectory), settings.TexturesDirectory);
        CopyToBuffer(m_ModelsDirectory, sizeof(m_ModelsDirectory), settings.ModelsDirectory);
        CopyToBuffer(m_ScenesDirectory, sizeof(m_ScenesDirectory), settings.ScenesDirectory);
        CopyToBuffer(m_ScriptsDirectory, sizeof(m_ScriptsDirectory), settings.ScriptsDirectory);
        CopyToBuffer(m_TerrainDirectory, sizeof(m_TerrainDirectory), settings.TerrainDirectory);
        CopyTextToBuffer(
            m_BuildConfiguration, sizeof(m_BuildConfiguration), settings.BuildConfiguration);
        m_LoadedSettings = settings;
        m_SettingsError.clear();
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
            if (m_LoadedProjectFile != project->GetProjectFilePath().generic_string() ||
                !(m_LoadedSettings == settings))
            {
                m_LoadedProjectFile = project->GetProjectFilePath().generic_string();
                SyncBuffers(settings);
            }

            ImGui::Text("Project: %s", settings.Name.c_str());
            ImGui::Text("Version: %s", settings.Version.c_str());
            ImGui::Text("Engine Version: %s (running %s)",
                settings.EngineVersion.empty() ? "unspecified" : settings.EngineVersion.c_str(),
                std::string{GetEngineVersionString()}.c_str());
            ImGui::Text("Project ID: %s", settings.Id.ToString().c_str());
            ImGui::TextUnformatted("Project file:");
            ImGui::TextWrapped("%s", project->GetProjectFilePath().string().c_str());
            ImGui::TextUnformatted("Asset root:");
            ImGui::TextWrapped("%s", project->GetRoot().string().c_str());
            ImGui::Text("Primary Scene: %s",
                settings.StartupScene.empty() ? "(not set)" : settings.StartupScene.generic_string().c_str());
            if (!settings.StartupScene.empty() && context.Owner)
            {
                ImGui::SameLine();
                if (ImGui::Button("Clear Primary Scene"))
                {
                    ProjectSettings cleared = settings;
                    cleared.StartupScene.clear();
                    std::string clearError;
                    if (context.Owner->UpdateProjectSettings(cleared, &clearError))
                    {
                        if (context.ConsoleMessages)
                            context.ConsoleMessages->push_back("Cleared Primary Scene.");
                    }
                    else
                    {
                        m_SettingsError = clearError;
                    }
                }
            }
            ImGui::TextUnformatted("Asset database:");
            ImGui::TextWrapped("%s", project->GetDatabasePath().string().c_str());

            std::error_code filesystemError;
            const bool databaseExists = std::filesystem::is_regular_file(project->GetDatabasePath(), filesystemError);
            ImGui::Text("Database state: %s",
                registry.IsDirty() ? "modified (unsaved)" : "up to date");
            ImGui::Text("Database file: %s", databaseExists && !filesystemError ? "present" : "missing");

            ImGui::Separator();
            ImGui::TextUnformatted("Resource Locations");
            ImGui::TextDisabled("Leave a field empty to use an existing matching project folder or a default on demand.");
            ImGui::TextDisabled("Paths are relative to the project root. No folders are created until assets are written.");

            bool changed = false;
            changed |= ImGui::InputTextWithHint("Materials", "materials", m_MaterialsDirectory,
                sizeof(m_MaterialsDirectory));
            changed |= ImGui::InputTextWithHint("Shaders", "shaders", m_ShadersDirectory,
                sizeof(m_ShadersDirectory));
            changed |= ImGui::InputTextWithHint("Textures", "textures", m_TexturesDirectory,
                sizeof(m_TexturesDirectory));
            changed |= ImGui::InputTextWithHint("Models", "models", m_ModelsDirectory,
                sizeof(m_ModelsDirectory));
            changed |= ImGui::InputTextWithHint("Scenes", "scenes (empty = project root)", m_ScenesDirectory,
                sizeof(m_ScenesDirectory));
            changed |= ImGui::InputTextWithHint("Scripts", "src", m_ScriptsDirectory,
                sizeof(m_ScriptsDirectory));
            changed |= ImGui::InputTextWithHint("Terrain", "terrain", m_TerrainDirectory,
                sizeof(m_TerrainDirectory));
            if (changed)
                m_SettingsError.clear();

            const ProjectResourceLocations resolved = ResolveProjectLocations(settings, project->GetRoot());
            ImGui::TextDisabled("Resolved: materials=%s shaders=%s scenes=%s scripts=%s",
                resolved.Materials.generic_string().c_str(),
                resolved.Shaders.generic_string().c_str(),
                resolved.Scenes.empty() ? "." : resolved.Scenes.generic_string().c_str(),
                resolved.Scripts.generic_string().c_str());

            ImGui::Separator();
            ImGui::TextUnformatted("CMake Build");
            ImGui::TextDisabled("Projects build from CMakeLists.txt at the project root into .build/.");
            const std::filesystem::path cmakeFile = GetProjectCMakeListsFile(project->GetRoot());
            std::error_code cmakeError;
            const bool cmakeExists = !cmakeFile.empty() &&
                std::filesystem::is_regular_file(cmakeFile, cmakeError) && !cmakeError;
            ImGui::Text("CMake file: %s (%s)",
                cmakeFile.generic_string().c_str(),
                cmakeExists ? "found" : "missing");
            ImGui::Text("Build directory: %s/", DefaultProjectBuildDirectory);
            if (ImGui::InputTextWithHint("Build Configuration", "Debug, Release, or custom (optional)",
                    m_BuildConfiguration, sizeof(m_BuildConfiguration)))
                m_SettingsError.clear();
            if (context.Owner)
            {
                const std::filesystem::path builtExecutable = context.Owner->GetLastBuiltExecutable();
                ImGui::TextDisabled("Built executable: %s",
                    builtExecutable.empty() ? "(none)" : builtExecutable.generic_string().c_str());
                if (context.Owner->HasBuildMetadata())
                {
                    ImGui::TextDisabled("Build state: %s",
                        context.Owner->IsProjectBuildOutdated()
                            ? "outdated (rebuild required)"
                            : "up to date");
                }
            }

            if (ImGui::Button("Save Project Settings") && context.Owner)
            {
                ProjectSettings updated = settings;
                updated.MaterialsDirectory = PathFromBuffer(m_MaterialsDirectory);
                updated.ShadersDirectory = PathFromBuffer(m_ShadersDirectory);
                updated.TexturesDirectory = PathFromBuffer(m_TexturesDirectory);
                updated.ModelsDirectory = PathFromBuffer(m_ModelsDirectory);
                updated.ScenesDirectory = PathFromBuffer(m_ScenesDirectory);
                updated.ScriptsDirectory = PathFromBuffer(m_ScriptsDirectory);
                updated.TerrainDirectory = PathFromBuffer(m_TerrainDirectory);
                updated.BuildConfiguration = TextFromBuffer(m_BuildConfiguration);
                std::string error;
                if (context.Owner->UpdateProjectSettings(updated, &error))
                {
                    m_LoadedSettings = updated;
                    m_SettingsError.clear();
                    if (context.ConsoleMessages)
                        context.ConsoleMessages->push_back("Saved project settings.");
                }
                else
                {
                    m_SettingsError = error;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Clear Locations"))
            {
                SyncBuffers(ProjectSettings{
                    .Id = settings.Id,
                    .Name = settings.Name,
                    .Version = settings.Version,
                    .StartupScene = settings.StartupScene,
                    .AssetDatabase = settings.AssetDatabase,
                    .BuildConfiguration = settings.BuildConfiguration
                });
            }
            if (!m_SettingsError.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", m_SettingsError.c_str());
        }
        else
        {
            ImGui::TextUnformatted("Transient asset root mode (no .mofai project file).");
            ImGui::TextUnformatted("Asset root:");
            ImGui::TextWrapped("%s", registry.GetRoot().string().c_str());
            ImGui::TextDisabled("Transient scans stay in memory and are not written to .mofai.");
        }

        ImGui::Separator();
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
