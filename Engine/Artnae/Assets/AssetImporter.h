#pragma once

#include "Asset.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Artnae
{
    struct AssetImportResult
    {
        // Project-root-relative normalized paths referenced by the asset.
        std::vector<std::filesystem::path> Dependencies;
    };

    // Extracts metadata and dependency references from source assets without touching the database or GPU.
    class AssetImporter
    {
    public:
        [[nodiscard]] bool Import(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& relativePath,
            AssetType type,
            AssetImportResult& result,
            std::string* error = nullptr) const;
    };
}
