#pragma once

#include "ResourceTypes.h"

#include <filesystem>
#include <string>

namespace Mofai
{
    // Loads supported 3D model formats through Assimp into CPU meshes, materials, node hierarchy,
    // skeleton, and animation clips. Skinned meshes retain bind positions and per-vertex bone
    // influences for CPU skinning. Supported extensions: .3ds, .dae, .fbx, .glb, .gltf, .obj,
    // .ply, and .stl (case-insensitive).
    [[nodiscard]] bool LoadModelFile(
        const std::filesystem::path& path,
        ModelData& outModel,
        std::string* error = nullptr);
}
