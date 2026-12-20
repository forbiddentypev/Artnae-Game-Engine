#pragma once

#include "ResourceTypes.h"

#include <filesystem>
#include <string>

namespace Artnae
{
    // Loads common 3D model formats through Assimp into CPU meshes, skeleton, and animation clips.
    // Skinned meshes retain bind positions and per-vertex bone influences for CPU skinning.
    [[nodiscard]] bool LoadModelFile(
        const std::filesystem::path& path,
        ModelData& outModel,
        std::string* error = nullptr);
}
