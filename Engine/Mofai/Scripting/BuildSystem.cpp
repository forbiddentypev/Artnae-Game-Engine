#include "BuildSystem.h"

#include <array>
#include <cstdio>
#include <regex>
#include <sstream>
#include <system_error>

#if !defined(_WIN32)
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace Mofai::Scripting
{
    namespace
    {
        std::pair<std::string, bool> ExecuteProcess(const std::vector<std::string>& args)
        {
            if (args.empty())
                return {"Empty command.", false};

#if !defined(_WIN32)
            int pipeFds[2]{-1, -1};
            if (pipe(pipeFds) != 0)
                return {"Failed to create process pipe.", false};

            const pid_t pid = fork();
            if (pid < 0)
            {
                close(pipeFds[0]);
                close(pipeFds[1]);
                return {"Failed to fork build process.", false};
            }

            if (pid == 0)
            {
                close(pipeFds[0]);
                dup2(pipeFds[1], STDOUT_FILENO);
                dup2(pipeFds[1], STDERR_FILENO);
                close(pipeFds[1]);

                std::vector<char*> argv;
                argv.reserve(args.size() + 1);
                for (const std::string& arg : args)
                    argv.push_back(const_cast<char*>(arg.c_str()));
                argv.push_back(nullptr);

                execvp(argv[0], argv.data());
                _exit(127);
            }

            close(pipeFds[1]);
            std::string output;
            std::array<char, 8192> buffer{};
            while (true)
            {
                const ssize_t bytesRead = read(pipeFds[0], buffer.data(), buffer.size());
                if (bytesRead <= 0)
                    break;
                output.append(buffer.data(), static_cast<std::size_t>(bytesRead));
            }
            close(pipeFds[0]);

            int status = 0;
            if (waitpid(pid, &status, 0) < 0)
                return {std::move(output), false};
            return {std::move(output), WIFEXITED(status) && WEXITSTATUS(status) == 0};
#else
            std::ostringstream command;
            for (std::size_t i = 0; i < args.size(); ++i)
            {
                if (i > 0)
                    command << ' ';
                command << '"' << args[i] << '"';
            }
            command << " 2>&1";
            FILE* pipe = _popen(command.str().c_str(), "r");
            if (!pipe)
                return {"Failed to start build process.", false};
            std::string output;
            std::array<char, 4096> buffer{};
            while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe))
                output += buffer.data();
            const int status = _pclose(pipe);
            return {std::move(output), status == 0};
#endif
        }
    }

    std::vector<BuildDiagnostic> BuildSystem::ParseDiagnostics(const std::string& output)
    {
        std::vector<BuildDiagnostic> diagnostics;
        static const std::regex gccWithColPattern(
            R"(^(.+?):(\d+):(\d+):\s*(fatal error|error|warning|note):\s*(.*)$)");
        static const std::regex gccNoColPattern(
            R"(^(.+?):(\d+):\s*(fatal error|error|warning|note):\s*(.*)$)");
        static const std::regex msvcPattern(
            R"(^(.+?)\((\d+),(\d+)\):\s*(warning|error)\s*[A-Za-z0-9]+:\s*(.*)$)");

        std::istringstream stream(output);
        std::string line;
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();

            std::smatch match;
            if (std::regex_match(line, match, gccWithColPattern))
            {
                diagnostics.push_back(BuildDiagnostic{
                    match[4].str(),
                    match[1].str(),
                    std::stoi(match[2].str()),
                    std::stoi(match[3].str()),
                    match[5].str()
                });
            }
            else if (std::regex_match(line, match, gccNoColPattern))
            {
                diagnostics.push_back(BuildDiagnostic{
                    match[3].str(),
                    match[1].str(),
                    std::stoi(match[2].str()),
                    1,
                    match[4].str()
                });
            }
            else if (std::regex_match(line, match, msvcPattern))
            {
                diagnostics.push_back(BuildDiagnostic{
                    match[4].str(),
                    match[1].str(),
                    std::stoi(match[2].str()),
                    std::stoi(match[3].str()),
                    match[5].str()
                });
            }
        }
        return diagnostics;
    }

    BuildResult BuildSystem::Configure(
        const std::filesystem::path& cmakeSourceDirectory,
        const std::filesystem::path& buildDirectory,
        std::string_view buildConfiguration,
        const std::vector<std::string>& extraArgs)
    {
        if (cmakeSourceDirectory.empty() || buildDirectory.empty())
            return {false, "CMake source and build directories must be non-empty.", {}};

        std::vector<std::string> args{
            "cmake",
            "-S", cmakeSourceDirectory.string(),
            "-B", buildDirectory.string()
        };
        if (!buildConfiguration.empty())
            args.push_back("-DCMAKE_BUILD_TYPE=" + std::string{buildConfiguration});
        for (const std::string& extra : extraArgs)
        {
            if (!extra.empty())
                args.push_back(extra);
        }
        auto [output, success] = ExecuteProcess(args);
        auto diagnostics = ParseDiagnostics(output);
        return {success, std::move(output), std::move(diagnostics)};
    }

    BuildResult BuildSystem::Build(
        const std::filesystem::path& buildDirectory,
        const std::filesystem::path& cmakeSourceDirectory,
        std::string_view buildConfiguration)
    {
        std::string combinedOutput;
        std::error_code error;
        const bool hasCache = std::filesystem::exists(buildDirectory / "CMakeCache.txt", error);

        if (!hasCache)
        {
            if (!cmakeSourceDirectory.empty() &&
                std::filesystem::exists(cmakeSourceDirectory / "CMakeLists.txt", error))
            {
                BuildResult configureResult =
                    Configure(cmakeSourceDirectory, buildDirectory, buildConfiguration);
                combinedOutput += configureResult.Output;
                if (!configureResult.Success)
                    return {false, std::move(combinedOutput), std::move(configureResult.Diagnostics)};
            }
            else if (!std::filesystem::exists(buildDirectory, error))
            {
                return {
                    false,
                    "Build directory does not exist and no CMakeLists.txt was found: " + buildDirectory.string(),
                    {}
                };
            }
        }

        std::vector<std::string> args{
            "cmake",
            "--build", buildDirectory.string()
        };
        if (!buildConfiguration.empty())
        {
            args.push_back("--config");
            args.push_back(std::string{buildConfiguration});
        }
        args.push_back("--parallel");
        auto [output, success] = ExecuteProcess(args);
        if (!combinedOutput.empty() && !output.empty() && combinedOutput.back() != '\n')
            combinedOutput += '\n';
        combinedOutput += output;
        auto diagnostics = ParseDiagnostics(combinedOutput);
        return {success, std::move(combinedOutput), std::move(diagnostics)};
    }

    BuildResult BuildSystem::RunHeaderTool(
        const std::filesystem::path& headerToolExecutable,
        const std::filesystem::path& header,
        const std::filesystem::path& outputDirectory,
        const std::vector<std::filesystem::path>& includeDirectories,
        const std::filesystem::path& outputFile)
    {
        std::vector<std::string> args{
            headerToolExecutable.string(),
            header.string(),
            outputDirectory.string()
        };
        if (!outputFile.empty())
        {
            args.push_back("--output");
            args.push_back(outputFile.string());
        }
        for (const auto& dir : includeDirectories)
        {
            args.push_back("-I");
            args.push_back(dir.string());
        }
        auto [output, success] = ExecuteProcess(args);
        auto diagnostics = ParseDiagnostics(output);
        return {success, std::move(output), std::move(diagnostics)};
    }
}
