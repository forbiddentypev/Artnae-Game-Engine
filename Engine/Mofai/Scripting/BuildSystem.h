#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Mofai::Scripting
{
    struct BuildDiagnostic
    {
        std::string Severity;
        std::string File;
        int Line = 0;
        int Column = 0;
        std::string Message;
    };

    struct BuildResult
    {
        bool Success = false;
        std::string Output;
        std::vector<BuildDiagnostic> Diagnostics;
        // Populated by ScriptEngine after a successful build from CMake build output metadata.
        std::filesystem::path Executable;
        std::vector<std::filesystem::path> Executables;
        std::string TargetName;
        std::string BuildConfiguration;
    };

    class BuildSystem
    {
    public:
        [[nodiscard]] BuildResult Configure(
            const std::filesystem::path& cmakeSourceDirectory,
            const std::filesystem::path& buildDirectory,
            std::string_view buildConfiguration = {},
            const std::vector<std::string>& extraArgs = {});

        [[nodiscard]] BuildResult Build(
            const std::filesystem::path& buildDirectory,
            const std::filesystem::path& cmakeSourceDirectory = {},
            std::string_view buildConfiguration = {});

        [[nodiscard]] BuildResult RunHeaderTool(
            const std::filesystem::path& headerToolExecutable,
            const std::filesystem::path& header,
            const std::filesystem::path& outputDirectory,
            const std::vector<std::filesystem::path>& includeDirectories = {},
            const std::filesystem::path& outputFile = {});

        [[nodiscard]] static std::vector<BuildDiagnostic> ParseDiagnostics(const std::string& output);
    };
}
