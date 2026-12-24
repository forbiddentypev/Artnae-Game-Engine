#pragma once

#include "ProjectSettings.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Mofai
{
    struct GeneratedProjectTemplate
    {
        std::filesystem::path CMakeLists;
        std::filesystem::path MainSource;
    };

    // Produces a safe CMake target name from a project name.
    [[nodiscard]] std::string SanitizeCMakeTargetName(std::string_view projectName);

    // Locates the Mofai engine source root from MOFAI_ENGINE_DIR, the build-time source path,
    // or by walking up from the current directory.
    [[nodiscard]] std::filesystem::path DiscoverEngineSourceDirectory();

    // Generates CMakeLists.txt plus a minimal RuntimeApplication source file using the
    // project's resolved source/build locations. Existing user files are never overwritten:
    // generation fails when CMakeLists.txt already exists and reuses an existing main.cpp.
    [[nodiscard]] bool GenerateCppProjectTemplate(
        const std::filesystem::path& projectRoot,
        const ProjectSettings& settings,
        const std::filesystem::path& engineSourceDirectory,
        GeneratedProjectTemplate* outTemplate = nullptr,
        std::string* error = nullptr);
}
