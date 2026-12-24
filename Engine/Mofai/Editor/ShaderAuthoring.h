#pragma once

#include <Assets/Assets.h>
#include <Project/ProjectLayout.h>

#include <filesystem>
#include <string>
#include <string_view>

namespace Mofai::Editor
{
    // Normalizes a user-entered shader path relative to the project root to a base path without
    // the .vert/.frag suffix. Empty, absolute, traversal, or other-extension paths are rejected.
    [[nodiscard]] std::filesystem::path NormalizeShaderPairBasePath(std::string_view value);

    // Creates a vertex/fragment shader pair (<base>.vert and <base>.frag) using the default lit
    // shader sources, registers both files, and returns their persistent AssetIds. Existing files
    // are never overwritten. locations only supplies the default suggestion when base is empty.
    [[nodiscard]] bool CreateShaderPairAsset(
        AssetRegistry& registry,
        const ProjectResourceLocations& locations,
        std::string_view relativeBasePath,
        AssetId& outVertex,
        AssetId& outFragment,
        std::string* error = nullptr);
}
