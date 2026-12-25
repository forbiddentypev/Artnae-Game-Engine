#pragma once

#include "BuildSystem.h"

#include <filesystem>
#include <future>
#include <string>
#include <vector>

namespace Mofai::Scripting
{
    // Persisted record of the latest successful build. Paths are stored relative to the project
    // root when inside it and absolute otherwise, and are resolved on load.
    struct ProjectBuildMetadata
    {
        std::filesystem::path CMakeRootFile;
        std::filesystem::path BuildDirectory;
        std::string BuildConfiguration;
        std::string TargetName;
        std::filesystem::path Executable;
        std::vector<std::filesystem::path> Executables;

        bool operator==(const ProjectBuildMetadata&) const = default;
    };

    class ScriptEngine
    {
    public:
        explicit ScriptEngine(std::filesystem::path projectDirectory);
        // buildDirectory may be absolute or relative to projectDirectory. Empty selects <project>/build.
        ScriptEngine(std::filesystem::path projectDirectory, std::filesystem::path buildDirectory);
        // cmakeRootFile may be absolute or relative to projectDirectory. Empty keeps the default
        // <projectDirectory>/CMakeLists.txt. buildConfiguration may be empty for the CMake default.
        ScriptEngine(
            std::filesystem::path projectDirectory,
            std::filesystem::path buildDirectory,
            std::filesystem::path cmakeRootFile,
            std::string buildConfiguration = {});

        [[nodiscard]] const std::filesystem::path& GetProjectDirectory() const noexcept
        {
            return m_ProjectDirectory;
        }
        [[nodiscard]] const std::filesystem::path& GetBuildDirectory() const noexcept
        {
            return m_BuildDirectory;
        }
        [[nodiscard]] const std::filesystem::path& GetCMakeRootFile() const noexcept
        {
            return m_CMakeRootFile;
        }
        [[nodiscard]] const std::string& GetBuildConfiguration() const noexcept
        {
            return m_BuildConfiguration;
        }
        // Resolves the configured CMakeLists.txt, or <project>/CMakeLists.txt when unset.
        [[nodiscard]] std::filesystem::path ResolveCMakeListsFile() const;
        [[nodiscard]] std::filesystem::path ResolveCMakeProjectRoot() const;
        [[nodiscard]] std::filesystem::path FindHeaderToolExecutable() const;

        [[nodiscard]] BuildResult GenerateReflectionForHeader(
            const std::filesystem::path& header,
            const std::filesystem::path& outputDirectory = {},
            const std::vector<std::filesystem::path>& includeDirectories = {});

        [[nodiscard]] BuildResult GenerateProjectReflection(const std::filesystem::path& scanRoot = {});

        // Configures and builds the configured CMake project, discovers executable artifacts from
        // CMake File API output metadata, and records the latest successful build metadata.
        [[nodiscard]] BuildResult BuildCurrentProject();
        [[nodiscard]] std::future<BuildResult> BuildCurrentProjectAsync();

        [[nodiscard]] static std::filesystem::path GetBuildMetadataPath(
            const std::filesystem::path& projectDirectory);
        [[nodiscard]] static bool LoadBuildMetadata(
            const std::filesystem::path& projectDirectory,
            ProjectBuildMetadata& outMetadata,
            std::string* error = nullptr);
        [[nodiscard]] static bool SaveBuildMetadata(
            const std::filesystem::path& projectDirectory,
            const ProjectBuildMetadata& metadata,
            std::string* error = nullptr);
        // True when a source or CMake file is newer than the recorded built executable, or when
        // the recorded build used a different CMake root/build directory/configuration than the
        // expected values. Empty expected values skip the corresponding configuration comparison.
        [[nodiscard]] static bool IsBuildOutdated(
            const std::filesystem::path& projectDirectory,
            const ProjectBuildMetadata& metadata,
            const std::filesystem::path& expectedCMakeRootFile = {},
            std::string_view expectedBuildConfiguration = {},
            const std::filesystem::path& expectedBuildDirectory = {});

    private:
        std::filesystem::path m_ProjectDirectory;
        std::filesystem::path m_BuildDirectory;
        std::filesystem::path m_CMakeRootFile;
        std::string m_BuildConfiguration;
        BuildSystem m_BuildSystem;
    };
}
