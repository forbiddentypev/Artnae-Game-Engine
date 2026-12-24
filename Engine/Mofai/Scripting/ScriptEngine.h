#pragma once

#include "BuildSystem.h"

#include <filesystem>
#include <future>
#include <vector>

namespace Mofai::Scripting
{
    class ScriptEngine
    {
    public:
        explicit ScriptEngine(std::filesystem::path projectDirectory);
        // buildDirectory may be absolute or relative to projectDirectory. Empty selects <project>/build.
        ScriptEngine(std::filesystem::path projectDirectory, std::filesystem::path buildDirectory);

        [[nodiscard]] const std::filesystem::path& GetProjectDirectory() const noexcept
        {
            return m_ProjectDirectory;
        }
        [[nodiscard]] const std::filesystem::path& GetBuildDirectory() const noexcept
        {
            return m_BuildDirectory;
        }
        [[nodiscard]] std::filesystem::path ResolveCMakeProjectRoot() const;
        [[nodiscard]] std::filesystem::path FindHeaderToolExecutable() const;

        [[nodiscard]] BuildResult GenerateReflectionForHeader(
            const std::filesystem::path& header,
            const std::filesystem::path& outputDirectory = {},
            const std::vector<std::filesystem::path>& includeDirectories = {});

        [[nodiscard]] BuildResult GenerateProjectReflection(const std::filesystem::path& scanRoot = {});

        [[nodiscard]] BuildResult BuildCurrentProject();
        [[nodiscard]] std::future<BuildResult> BuildCurrentProjectAsync();

    private:
        std::filesystem::path m_ProjectDirectory;
        std::filesystem::path m_BuildDirectory;
        BuildSystem m_BuildSystem;
    };
}
