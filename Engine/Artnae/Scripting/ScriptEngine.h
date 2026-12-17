#pragma once

#include "BuildSystem.h"

#include <filesystem>
#include <future>
#include <vector>

namespace Artnae::Scripting
{
    class ScriptEngine
    {
    public:
        explicit ScriptEngine(std::filesystem::path projectDirectory);

        [[nodiscard]] const std::filesystem::path& GetProjectDirectory() const noexcept
        {
            return m_ProjectDirectory;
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
        BuildSystem m_BuildSystem;
    };
}
