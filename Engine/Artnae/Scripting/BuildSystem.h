#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Artnae::Scripting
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
    };

    class BuildSystem
    {
    public:
        [[nodiscard]] BuildResult Build(const std::filesystem::path& buildDirectory, const std::filesystem::path& cmakeSourceDirectory = {});
        [[nodiscard]] static std::vector<BuildDiagnostic> ParseDiagnostics(const std::string& output);
    };
}
