#include "BuildSystem.h"

#include <array>
#include <cstdio>
#include <regex>
#include <sstream>

namespace Artnae::Scripting
{
    namespace
    {
        std::pair<std::string, bool> Execute(const std::string& command)
        {
            std::string output;
            std::array<char, 4096> buffer{};
            FILE* pipe = popen((command + " 2>&1").c_str(), "r");
            if (!pipe)
                return {"Failed to start build process.", false};
            while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe))
                output += buffer.data();
            const int status = pclose(pipe);
            return {output, status == 0};
        }
    }

    std::vector<BuildDiagnostic> BuildSystem::ParseDiagnostics(const std::string& output)
    {
        std::vector<BuildDiagnostic> diagnostics;
        std::regex gccPattern(R"(^([^:\n]+):(\d+):(\d+):\s*(fatal error|error|warning):\s*(.*)$)");
        std::regex msvcPattern(R"(^([^\n]+)\((\d+),(\d+)\):\s*(warning|error)\s*[A-Za-z0-9]+:\s*(.*)$)");
        std::istringstream stream(output);
        std::string line;
        while (std::getline(stream, line))
        {
            std::smatch match;
            if (std::regex_match(line, match, gccPattern))
                diagnostics.push_back({match[4].str(), match[1].str(), std::stoi(match[2].str()), std::stoi(match[3].str()), match[5].str()});
            else if (std::regex_match(line, match, msvcPattern))
                diagnostics.push_back({match[4].str(), match[1].str(), std::stoi(match[2].str()), std::stoi(match[3].str()), match[5].str()});
        }
        return diagnostics;
    }

    BuildResult BuildSystem::Build(const std::filesystem::path& buildDirectory, const std::filesystem::path& cmakeSourceDirectory)
    {
        std::ostringstream command;
        command << "cmake --build \"" << buildDirectory.string() << "\" --parallel";
        auto [output, success] = Execute(command.str());
        auto diagnostics = ParseDiagnostics(output);
        return {success, std::move(output), std::move(diagnostics)};
    }
}
