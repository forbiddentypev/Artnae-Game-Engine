#include "ProjectTemplate.h"

#include "ProjectLayout.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <system_error>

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

    std::filesystem::path DiscoverEngineSourceDirectory()
    {
        const char* environment = std::getenv("MOFAI_ENGINE_DIR");
        if (environment && *environment)
        {
            const std::filesystem::path candidate{environment};
            if (DirectoryHasEngineLayout(candidate))
            {
                std::error_code error;
                const auto canonical = std::filesystem::canonical(candidate, error);
                return error ? candidate : canonical;
            }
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
        const std::filesystem::path& engineSourceDirectory,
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
        const std::filesystem::path projectFileName =
            projectRoot / (settings.Name.empty() ? "Game.mofai" : "Project.mofai");

        std::string engineDirectory = engineSourceDirectory.empty()
            ? DiscoverEngineSourceDirectory().generic_string()
            : engineSourceDirectory.lexically_normal().generic_string();

        std::ostringstream cmake;
        cmake << "cmake_minimum_required(VERSION 3.22)\n\n";
        cmake << "project(" << targetName << " LANGUAGES CXX)\n\n";
        cmake << "set(CMAKE_CXX_STANDARD 20)\n";
        cmake << "set(CMAKE_CXX_STANDARD_REQUIRED ON)\n";
        cmake << "set(CMAKE_CXX_EXTENSIONS OFF)\n\n";
        cmake << "# Mofai engine source root. Set MOFAI_ENGINE_DIR in the environment or pass\n";
        cmake << "# -DMOFAI_ENGINE_DIR=/path/to/Mofai when configuring this project.\n";
        cmake << "if(NOT DEFINED MOFAI_ENGINE_DIR OR \"${MOFAI_ENGINE_DIR}\" STREQUAL \"\")\n";
        cmake << "    if(DEFINED ENV{MOFAI_ENGINE_DIR})\n";
        cmake << "        file(TO_CMAKE_PATH \"$ENV{MOFAI_ENGINE_DIR}\" MOFAI_ENGINE_DIR)\n";
        cmake << "    endif()\n";
        cmake << "endif()\n";
        if (!engineDirectory.empty())
        {
            cmake << "if(NOT DEFINED MOFAI_ENGINE_DIR OR \"${MOFAI_ENGINE_DIR}\" STREQUAL \"\")\n";
            cmake << "    set(MOFAI_ENGINE_DIR \"" << engineDirectory << "\")\n";
            cmake << "endif()\n";
        }
        cmake << "if(NOT EXISTS \"${MOFAI_ENGINE_DIR}/CMakeLists.txt\" OR NOT EXISTS "
                 "\"${MOFAI_ENGINE_DIR}/Engine/CMakeLists.txt\")\n";
        cmake << "    message(FATAL_ERROR \"Set MOFAI_ENGINE_DIR to the Mofai engine source root.\")\n";
        cmake << "endif()\n\n";
        cmake << "add_subdirectory(\"${MOFAI_ENGINE_DIR}\" \"${CMAKE_BINARY_DIR}/MofaiEngine\")\n\n";
        cmake << "add_executable(" << targetName << " \"${CMAKE_CURRENT_SOURCE_DIR}/"
              << sourceRelative.generic_string() << "\")\n";
        cmake << "target_include_directories(" << targetName << " PRIVATE\n";
        cmake << "    \"${MOFAI_ENGINE_DIR}/Engine\"\n";
        cmake << "    \"${MOFAI_ENGINE_DIR}/Engine/Mofai\"\n";
        cmake << ")\n";
        cmake << "target_link_libraries(" << targetName << " PRIVATE MofaiRuntime)\n\n";
        cmake << "if(WIN32)\n";
        cmake << "    target_compile_definitions(" << targetName << " PRIVATE MF_PLATFORM_WINDOWS)\n";
        cmake << "elseif(UNIX)\n";
        cmake << "    target_compile_definitions(" << targetName << " PRIVATE MF_PLATFORM_LINUX)\n";
        cmake << "endif()\n";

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
        (void)projectFileName;

        if (outTemplate)
        {
            outTemplate->CMakeLists = cmakeLists;
            outTemplate->MainSource = mainSource;
        }
        return true;
    }
}
