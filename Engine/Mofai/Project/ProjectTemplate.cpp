#include "ProjectTemplate.h"

#include "ProjectLayout.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

#if defined(__linux__)
    #include <limits.h>
    #include <unistd.h>
#elif defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace Mofai
{
    namespace
    {
        std::string ReplaceAll(std::string value, std::string_view from, std::string_view to)
        {
            std::size_t position = 0;
            while ((position = value.find(from, position)) != std::string::npos)
            {
                value.replace(position, from.size(), to);
                position += to.size();
            }
            return value;
        }

        bool WriteTextFile(const std::filesystem::path& path, std::string_view contents, std::string* error)
        {
            std::error_code filesystemError;
            if (!path.parent_path().empty())
            {
                std::filesystem::create_directories(path.parent_path(), filesystemError);
                if (filesystemError)
                {
                    if (error)
                        *error = "Could not create directory " + path.parent_path().string() + ": " +
                            filesystemError.message();
                    return false;
                }
            }
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output)
            {
                if (error)
                    *error = "Could not write generated project file: " + path.string();
                return false;
            }
            output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            output.flush();
            if (!output.good())
            {
                if (error)
                    *error = "Failed while writing generated project file: " + path.string();
                return false;
            }
            return true;
        }

        bool DirectoryHasEngineLayout(const std::filesystem::path& directory)
        {
            if (directory.empty())
                return false;
            std::error_code error;
            return std::filesystem::is_regular_file(directory / "CMakeLists.txt", error) && !error &&
                std::filesystem::is_regular_file(directory / "Engine" / "CMakeLists.txt", error) && !error;
        }

        std::filesystem::path GetCurrentExecutableDirectory()
        {
#if defined(__linux__)
            char buffer[PATH_MAX]{};
            const ssize_t length = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
            if (length > 0)
            {
                buffer[length] = '\0';
                return std::filesystem::path{buffer}.parent_path();
            }
#elif defined(_WIN32)
            char buffer[MAX_PATH]{};
            const DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
            if (length > 0 && length < MAX_PATH)
                return std::filesystem::path{buffer}.parent_path();
#endif
            return {};
        }

        std::filesystem::path CanonicalOrOriginal(const std::filesystem::path& path)
        {
            std::error_code error;
            const auto canonical = std::filesystem::canonical(path, error);
            return error ? path.lexically_normal() : canonical;
        }
    }

    std::string SanitizeCMakeTargetName(std::string_view projectName)
    {
        std::string result;
        result.reserve(projectName.size());
        for (const unsigned char character : projectName)
        {
            if (std::isalnum(character) || character == '_' || character == '-')
                result.push_back(static_cast<char>(character));
            else if (character == ' ')
                result.push_back('_');
        }
        if (result.empty())
            result = "Game";
        if (std::isdigit(static_cast<unsigned char>(result.front())))
            result.insert(result.begin(), '_');
        return result;
    }

    std::filesystem::path ResolveMofaiPackageDirectory(const std::filesystem::path& candidate)
    {
        if (candidate.empty())
            return {};

        const std::filesystem::path probes[] = {
            candidate,
            candidate / "lib" / "cmake" / "Mofai",
            candidate / "lib64" / "cmake" / "Mofai",
            candidate / "cmake" / "Mofai",
            candidate / "share" / "cmake" / "Mofai"
        };
        std::error_code error;
        for (const auto& probe : probes)
        {
            error.clear();
            if (std::filesystem::is_regular_file(probe / "MofaiConfig.cmake", error) && !error)
                return CanonicalOrOriginal(probe);
        }
        return {};
    }

    std::filesystem::path DiscoverEngineSdkDirectory()
    {
        for (const char* variable : {"MOFAI_SDK_DIR", "Mofai_DIR"})
        {
            const char* value = std::getenv(variable);
            if (value && *value)
            {
                const auto resolved = ResolveMofaiPackageDirectory(std::filesystem::path{value});
                if (!resolved.empty())
                    return resolved;
            }
        }

        const std::filesystem::path exeDir = GetCurrentExecutableDirectory();
        if (!exeDir.empty())
        {
            std::filesystem::path probe = exeDir;
            for (int depth = 0; depth < 4 && !probe.empty(); ++depth)
            {
                const auto resolved = ResolveMofaiPackageDirectory(probe);
                if (!resolved.empty())
                    return resolved;
                const std::filesystem::path parent = probe.parent_path();
                if (parent == probe)
                    break;
                probe = parent;
            }
        }

#ifdef MF_ENGINE_SDK_DIR
        {
            const auto resolved = ResolveMofaiPackageDirectory(std::filesystem::path{MF_ENGINE_SDK_DIR});
            if (!resolved.empty())
                return resolved;
        }
#endif

        std::error_code error;
        std::filesystem::path probe = std::filesystem::current_path(error);
        if (error)
            return {};
        while (!probe.empty())
        {
            for (const char* subdir : {"cmake/Mofai", "build/cmake/Mofai", "sdk"})
            {
                const auto resolved = ResolveMofaiPackageDirectory(probe / subdir);
                if (!resolved.empty())
                    return resolved;
            }
            const std::filesystem::path parent = probe.parent_path();
            if (parent == probe)
                break;
            probe = parent;
        }
        return {};
    }

    std::filesystem::path DiscoverEngineSourceDirectory()
    {
        const char* environment = std::getenv("MOFAI_ENGINE_DIR");
        if (environment && *environment)
        {
            const std::filesystem::path candidate{environment};
            if (DirectoryHasEngineLayout(candidate))
                return CanonicalOrOriginal(candidate);
        }
#ifdef MF_ENGINE_SOURCE_DIR
        {
            const std::filesystem::path candidate{MF_ENGINE_SOURCE_DIR};
            if (DirectoryHasEngineLayout(candidate))
                return candidate;
        }
#endif
        std::error_code error;
        std::filesystem::path probe = std::filesystem::current_path(error);
        if (error)
            return {};
        while (!probe.empty())
        {
            if (DirectoryHasEngineLayout(probe))
                return probe;
            const std::filesystem::path parent = probe.parent_path();
            if (parent == probe)
                break;
            probe = parent;
        }
        return {};
    }

    bool GenerateCppProjectTemplate(
        const std::filesystem::path& projectRoot,
        const ProjectSettings& settings,
        const std::filesystem::path& sdkDirectory,
        GeneratedProjectTemplate* outTemplate,
        std::string* error)
    {
        if (outTemplate)
            *outTemplate = {};
        if (error)
            error->clear();
        if (projectRoot.empty())
        {
            if (error)
                *error = "A project root is required to generate a C++ project.";
            return false;
        }
        std::error_code filesystemError;
        if (!std::filesystem::is_directory(projectRoot, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Project root is not an accessible directory: " + projectRoot.string();
            return false;
        }

        const std::filesystem::path cmakeLists = projectRoot / "CMakeLists.txt";
        if (std::filesystem::exists(cmakeLists, filesystemError) && !filesystemError)
        {
            if (error)
                *error = "A CMakeLists.txt already exists at the project root; it was left unchanged.";
            return false;
        }

        const ProjectResourceLocations locations = ResolveProjectLocations(settings, projectRoot);
        const std::filesystem::path sourceRelative = (locations.Scripts / "main.cpp").lexically_normal();
        const std::filesystem::path mainSource = projectRoot / sourceRelative;
        const std::string targetName = SanitizeCMakeTargetName(settings.Name.empty() ? "Game" : settings.Name);

        const std::filesystem::path resolvedSdk = sdkDirectory.empty()
            ? DiscoverEngineSdkDirectory()
            : sdkDirectory.lexically_normal();
        const std::string sdkHint = resolvedSdk.generic_string();

        std::ostringstream cmake;
        cmake << "cmake_minimum_required(VERSION 3.22)\n\n";
        cmake << "project(" << targetName << " LANGUAGES CXX)\n\n";
        cmake << "set(CMAKE_CXX_STANDARD 20)\n";
        cmake << "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n";
        cmake << "set(CMAKE_CXX_EXTENSIONS OFF)\n\n";
        cmake << "# Locate the precompiled Mofai Runtime SDK (does not rebuild the engine).\n";
        cmake << "# Override with -DMofai_DIR=/path/to/cmake/Mofai, -DCMAKE_PREFIX_PATH=/path/to/Mofai,\n";
        cmake << "# or the MOFAI_SDK_DIR environment variable.\n";
        cmake << "if(NOT DEFINED Mofai_DIR OR \"${Mofai_DIR}\" STREQUAL \"\")\n";
        cmake << "    if(DEFINED ENV{MOFAI_SDK_DIR})\n";
        cmake << "        file(TO_CMAKE_PATH \"$ENV{MOFAI_SDK_DIR}\" _mofai_sdk_hint)\n";
        cmake << "        if(EXISTS \"${_mofai_sdk_hint}/MofaiConfig.cmake\")\n";
        cmake << "            set(Mofai_DIR \"${_mofai_sdk_hint}\")\n";
        cmake << "        elseif(EXISTS \"${_mofai_sdk_hint}/lib/cmake/Mofai/MofaiConfig.cmake\")\n";
        cmake << "            set(Mofai_DIR \"${_mofai_sdk_hint}/lib/cmake/Mofai\")\n";
        cmake << "        elseif(EXISTS \"${_mofai_sdk_hint}/lib64/cmake/Mofai/MofaiConfig.cmake\")\n";
        cmake << "            set(Mofai_DIR \"${_mofai_sdk_hint}/lib64/cmake/Mofai\")\n";
        cmake << "        elseif(EXISTS \"${_mofai_sdk_hint}/cmake/Mofai/MofaiConfig.cmake\")\n";
        cmake << "            set(Mofai_DIR \"${_mofai_sdk_hint}/cmake/Mofai\")\n";
        cmake << "        else()\n";
        cmake << "            list(APPEND CMAKE_PREFIX_PATH \"${_mofai_sdk_hint}\")\n";
        cmake << "        endif()\n";
        cmake << "    endif()\n";
        cmake << "endif()\n";
        if (!sdkHint.empty())
        {
            cmake << "if(NOT DEFINED Mofai_DIR OR \"${Mofai_DIR}\" STREQUAL \"\")\n";
            cmake << "    set(_mofai_default_sdk \"" << sdkHint << "\")\n";
            cmake << "    if(EXISTS \"${_mofai_default_sdk}/MofaiConfig.cmake\")\n";
            cmake << "        set(Mofai_DIR \"${_mofai_default_sdk}\")\n";
            cmake << "    elseif(EXISTS \"${_mofai_default_sdk}/lib/cmake/Mofai/MofaiConfig.cmake\")\n";
            cmake << "        set(Mofai_DIR \"${_mofai_default_sdk}/lib/cmake/Mofai\")\n";
            cmake << "    elseif(EXISTS \"${_mofai_default_sdk}/lib64/cmake/Mofai/MofaiConfig.cmake\")\n";
            cmake << "        set(Mofai_DIR \"${_mofai_default_sdk}/lib64/cmake/Mofai\")\n";
            cmake << "    elseif(EXISTS \"${_mofai_default_sdk}/cmake/Mofai/MofaiConfig.cmake\")\n";
            cmake << "        set(Mofai_DIR \"${_mofai_default_sdk}/cmake/Mofai\")\n";
            cmake << "    else()\n";
            cmake << "        list(APPEND CMAKE_PREFIX_PATH \"${_mofai_default_sdk}\")\n";
            cmake << "    endif()\n";
            cmake << "endif()\n";
        }
        cmake << "\nfind_package(Mofai REQUIRED)\n\n";
        cmake << "add_executable(" << targetName << " \"${CMAKE_CURRENT_SOURCE_DIR}/"
              << sourceRelative.generic_string() << "\")\n";
        cmake << "target_link_libraries(" << targetName << " PRIVATE Mofai::Runtime)\n";

        const bool mainExists = std::filesystem::is_regular_file(mainSource, filesystemError) && !filesystemError;
        if (!mainExists)
        {
            const std::string projectFileSuggestion = settings.Name.empty()
                ? std::string{"Game.mofai"}
                : ReplaceAll(settings.Name, " ", "-") + ".mofai";
            std::ostringstream source;
            source << "#include <Runtime/RuntimeApplication.h>\n\n";
            source << "#include <filesystem>\n";
            source << "#include <string>\n\n";
            source << "namespace\n{\n";
            source << "    class GameApplication final : public Mofai::RuntimeApplication\n";
            source << "    {\n";
            source << "    public:\n";
            source << "        using RuntimeApplication::RuntimeApplication;\n\n";
            source << "    protected:\n";
            source << "        bool OnGameStart(std::string& error) override\n";
            source << "        {\n";
            source << "            (void)error;\n";
            source << "            return true;\n";
            source << "        }\n";
            source << "    };\n\n";
            source << "    std::filesystem::path FindProjectFile(int argc, char** argv)\n";
            source << "    {\n";
            source << "        if (argc > 1 && argv[1] && *argv[1])\n";
            source << "            return std::filesystem::path{argv[1]};\n";
            source << "        const std::filesystem::path besideExecutable =\n";
            source << "            std::filesystem::current_path() / \"" << projectFileSuggestion << "\";\n";
            source << "        return besideExecutable;\n";
            source << "    }\n";
            source << "}\n\n";
            source << "int main(int argc, char** argv)\n";
            source << "{\n";
            source << "    GameApplication application(FindProjectFile(argc, argv));\n";
            source << "    if (!application.Run() || !application.IsSuccessful())\n";
            source << "        return 1;\n";
            source << "    return 0;\n";
            source << "}\n";
            if (!WriteTextFile(mainSource, source.str(), error))
                return false;
        }

        if (!WriteTextFile(cmakeLists, cmake.str(), error))
        {
            std::error_code removeError;
            if (!mainExists)
            {
                std::filesystem::remove(mainSource, removeError);
                std::filesystem::remove(sourceRelative.parent_path().empty()
                        ? std::filesystem::path{}
                        : projectRoot / sourceRelative.parent_path(), removeError);
            }
            return false;
        }

        if (outTemplate)
        {
            outTemplate->CMakeLists = cmakeLists;
            outTemplate->MainSource = mainSource;
        }
        return true;
    }
}
