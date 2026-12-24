#include "ScriptEngine.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace Mofai::Scripting
{
    namespace
    {
        bool FileContainsReflectionMacros(const std::filesystem::path& header)
        {
            std::ifstream stream(header, std::ios::binary);
            if (!stream)
                return false;
            std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            return content.find("NCLASS(") != std::string::npos ||
                content.find("NSTRUCT(") != std::string::npos ||
                content.find("NENUM(") != std::string::npos;
        }

        bool IsHeaderExtension(const std::filesystem::path& path)
        {
            const std::string ext = path.extension().string();
            return ext == ".h" || ext == ".hpp" || ext == ".hh";
        }
    }

    ScriptEngine::ScriptEngine(std::filesystem::path projectDirectory)
        : ScriptEngine(std::move(projectDirectory), {})
    {
    }

    ScriptEngine::ScriptEngine(
        std::filesystem::path projectDirectory,
        std::filesystem::path buildDirectory)
        : m_ProjectDirectory(std::move(projectDirectory))
    {
        if (buildDirectory.empty())
            m_BuildDirectory = m_ProjectDirectory / "build";
        else if (buildDirectory.is_relative())
            m_BuildDirectory = (m_ProjectDirectory / buildDirectory).lexically_normal();
        else
            m_BuildDirectory = buildDirectory.lexically_normal();
    }

    std::filesystem::path ScriptEngine::ResolveCMakeProjectRoot() const
    {
        std::error_code error;
        std::filesystem::path probe = std::filesystem::weakly_canonical(m_ProjectDirectory, error);
        if (error || probe.empty())
            probe = m_ProjectDirectory;

        while (!probe.empty())
        {
            if (std::filesystem::is_regular_file(probe / "CMakeLists.txt", error))
                return probe;
            const std::filesystem::path parent = probe.parent_path();
            if (parent == probe)
                break;
            probe = parent;
        }
        return m_ProjectDirectory;
    }

    std::filesystem::path ScriptEngine::FindHeaderToolExecutable() const
    {
        const std::filesystem::path root = ResolveCMakeProjectRoot();
#ifdef _WIN32
        const char* exeName = "MofaiHeaderTool.exe";
#else
        const char* exeName = "MofaiHeaderTool";
#endif
        const std::vector<std::filesystem::path> candidates{
            root / "build" / "bin" / exeName,
            root / "build" / "bin" / "Debug" / exeName,
            root / "build" / "bin" / "Release" / exeName,
            root / "build" / "bin" / "RelWithDebInfo" / exeName,
            m_ProjectDirectory / "build" / "bin" / exeName
        };
        std::error_code error;
        for (const auto& candidate : candidates)
        {
            if (std::filesystem::is_regular_file(candidate, error))
                return candidate;
        }
        return {};
    }

    BuildResult ScriptEngine::GenerateReflectionForHeader(
        const std::filesystem::path& header,
        const std::filesystem::path& outputDirectory,
        const std::vector<std::filesystem::path>& includeDirectories)
    {
        const std::filesystem::path headerTool = FindHeaderToolExecutable();
        if (headerTool.empty())
            return {false, "MofaiHeaderTool executable was not found in the project build directory.", {}};

        const std::filesystem::path root = ResolveCMakeProjectRoot();
        const std::filesystem::path resolvedOutDir = outputDirectory.empty()
            ? (root / "build" / "GeneratedReflection")
            : outputDirectory;

        std::vector<std::filesystem::path> includes = includeDirectories;
        std::error_code error;
        const std::filesystem::path engineMofai = root / "Engine" / "Mofai";
        if (std::filesystem::is_directory(engineMofai, error))
            includes.push_back(engineMofai);

        return m_BuildSystem.RunHeaderTool(
            headerTool,
            header,
            resolvedOutDir,
            includes,
            resolvedOutDir / (header.stem().string() + ".generated.cpp"));
    }

    BuildResult ScriptEngine::GenerateProjectReflection(const std::filesystem::path& scanRoot)
    {
        const std::filesystem::path targetRoot = scanRoot.empty() ? m_ProjectDirectory : scanRoot;
        std::error_code error;
        if (!std::filesystem::is_directory(targetRoot, error))
            return {true, {}, {}};

        std::vector<std::filesystem::path> reflectedHeaders;
        for (std::filesystem::recursive_directory_iterator it(
                 targetRoot, std::filesystem::directory_options::skip_permission_denied, error), end;
             it != end;
             it.increment(error))
        {
            if (error)
                break;
            if (it->is_regular_file(error) && IsHeaderExtension(it->path()) && FileContainsReflectionMacros(it->path()))
                reflectedHeaders.push_back(it->path());
        }

        if (reflectedHeaders.empty())
            return {true, {}, {}};

        const std::filesystem::path headerTool = FindHeaderToolExecutable();
        if (headerTool.empty())
            return {true, "Skipping reflection generation: MofaiHeaderTool not built yet.", {}};

        BuildResult aggregate;
        aggregate.Success = true;
        for (const auto& header : reflectedHeaders)
        {
            BuildResult step = GenerateReflectionForHeader(header);
            if (!step.Output.empty())
            {
                if (!aggregate.Output.empty() && aggregate.Output.back() != '\n')
                    aggregate.Output += '\n';
                aggregate.Output += step.Output;
            }
            aggregate.Diagnostics.insert(
                aggregate.Diagnostics.end(), step.Diagnostics.begin(), step.Diagnostics.end());
            if (!step.Success)
                aggregate.Success = false;
        }
        return aggregate;
    }

    BuildResult ScriptEngine::BuildCurrentProject()
    {
        std::error_code error;
        const std::filesystem::path cmakeFile = m_ProjectDirectory / "CMakeLists.txt";
        if (m_ProjectDirectory.empty() || !std::filesystem::is_regular_file(cmakeFile, error))
        {
            return {false, "Cannot build current project: no CMakeLists.txt found at " +
                cmakeFile.string() + ".", {}};
        }

        BuildResult reflectionResult = GenerateProjectReflection(m_ProjectDirectory);
        if (!reflectionResult.Success)
            return reflectionResult;

        const std::filesystem::path root = ResolveCMakeProjectRoot();
        const std::filesystem::path buildDirectory = m_BuildDirectory.empty()
            ? (m_ProjectDirectory / "build")
            : m_BuildDirectory;
        BuildResult buildResult = m_BuildSystem.Build(buildDirectory, root);
        if (!reflectionResult.Output.empty())
        {
            std::string combined = reflectionResult.Output;
            if (!combined.empty() && combined.back() != '\n')
                combined += '\n';
            combined += buildResult.Output;
            buildResult.Output = std::move(combined);
        }
        if (!reflectionResult.Diagnostics.empty())
        {
            buildResult.Diagnostics.insert(
                buildResult.Diagnostics.begin(),
                reflectionResult.Diagnostics.begin(),
                reflectionResult.Diagnostics.end());
        }
        return buildResult;
    }

    std::future<BuildResult> ScriptEngine::BuildCurrentProjectAsync()
    {
        return std::async(std::launch::async,
            [projectDir = m_ProjectDirectory, buildDir = m_BuildDirectory]() {
                ScriptEngine engine(projectDir, buildDir);
                return engine.BuildCurrentProject();
            });
    }
}
