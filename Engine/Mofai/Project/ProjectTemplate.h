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

    // Returns the CMake package directory containing MofaiConfig.cmake when given either that
    // directory itself or a Mofai installation/prefix root; empty otherwise.
    [[nodiscard]] std::filesystem::path ResolveMofaiPackageDirectory(
        const std::filesystem::path& candidate);

    // Locates the precompiled Mofai SDK CMake package directory from MOFAI_SDK_DIR, Mofai_DIR,
    // relative to the running executable, the build-tree SDK directory, or walking up from cwd.
    [[nodiscard]] std::filesystem::path DiscoverEngineSdkDirectory();

    // Locates the Mofai engine source root from MOFAI_ENGINE_DIR, the build-time source path,
    // or by walking up from the current directory (used for engine development, not game builds).
    [[nodiscard]] std::filesystem::path DiscoverEngineSourceDirectory();

    // Generates CMakeLists.txt (consuming the precompiled SDK via find_package(Mofai REQUIRED))
    // plus a minimal RuntimeApplication source file using the project's resolved source location.
    // Existing user files are never overwritten: generation fails when CMakeLists.txt already
    // exists and reuses an existing main.cpp.
    [[nodiscard]] bool GenerateCppProjectTemplate(
        const std::filesystem::path& projectRoot,
        const ProjectSettings& settings,
        const std::filesystem::path& sdkDirectory,
        GeneratedProjectTemplate* outTemplate = nullptr,
        std::string* error = nullptr);
}
