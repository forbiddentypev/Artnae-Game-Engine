#pragma once

#include "ProjectFile.h"
#include "ProjectSettings.h"

#include <Assets/Assets.h>
#include <Core/EngineVersion.h>

#include <filesystem>
#include <string>
#include <vector>

namespace Mofai
{
    // Active project model: persisted settings, resolved root, and the owned asset registry/database.
    class Project
    {
    public:
        Project() = default;
        Project(const Project&) = default;
        Project& operator=(const Project&) = default;
        Project(Project&&) noexcept = default;
        Project& operator=(Project&&) noexcept = default;

        [[nodiscard]] bool IsValid() const noexcept;
        [[nodiscard]] const ProjectSettings& GetSettings() const noexcept { return m_Settings; }
        [[nodiscard]] const std::filesystem::path& GetRoot() const noexcept { return m_Root; }
        [[nodiscard]] const std::filesystem::path& GetProjectFilePath() const noexcept { return m_ProjectFilePath; }
        [[nodiscard]] const std::filesystem::path& GetDatabasePath() const noexcept;
        [[nodiscard]] AssetRegistry& GetAssetRegistry() noexcept { return m_Registry; }
        [[nodiscard]] const AssetRegistry& GetAssetRegistry() const noexcept { return m_Registry; }
        [[nodiscard]] const EngineVersionCheck& GetVersionCheck() const noexcept { return m_VersionCheck; }

        // Project-level warnings and current asset registry warnings, without duplicates.
        [[nodiscard]] std::vector<std::string> GetWarnings() const;
        [[nodiscard]] const std::vector<std::string>& GetProjectWarnings() const noexcept { return m_Warnings; }

    private:
        friend class ProjectManager;

        ProjectSettings m_Settings;
        std::filesystem::path m_ProjectFilePath;
        std::filesystem::path m_Root;
        AssetRegistry m_Registry;
        EngineVersionCheck m_VersionCheck;
        std::vector<std::string> m_Warnings;
    };
}

#include "ProjectManager.h"
