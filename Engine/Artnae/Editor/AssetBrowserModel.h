#pragma once

#include "EditorIcons.h"

#include <Assets/Asset.h>
#include <Assets/AssetRegistry.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Artnae::Editor::AssetBrowserModel
{
    struct Breadcrumb
    {
        std::string Label;
        std::filesystem::path Folder;
    };

    // Normalizes a project-relative folder path; the asset root is an empty path.
    [[nodiscard]] std::filesystem::path NormalizeFolder(const std::filesystem::path& folder);
    // Returns the deepest ancestor of folder that still contains registry records (or the root).
    [[nodiscard]] std::filesystem::path ResolveExistingFolder(
        const AssetRegistry& registry,
        const std::filesystem::path& folder);
    [[nodiscard]] std::filesystem::path GetParentFolder(const std::filesystem::path& folder);
    [[nodiscard]] std::vector<Breadcrumb> BuildBreadcrumbs(
        const std::filesystem::path& folder,
        std::string_view rootLabel = "Assets");

    // Direct children of folder derived from registry records.
    [[nodiscard]] std::vector<std::filesystem::path> GetChildFolders(
        const AssetRegistry& registry,
        const std::filesystem::path& folder);
    [[nodiscard]] std::vector<const AssetRecord*> GetFolderAssets(
        const AssetRegistry& registry,
        const std::filesystem::path& folder);
    // Finds assets recursively below folder whose project-relative path contains filter (case-insensitive).
    [[nodiscard]] std::vector<const AssetRecord*> SearchAssets(
        const AssetRegistry& registry,
        const std::filesystem::path& folder,
        std::string_view filter);

    [[nodiscard]] bool FolderContainsScript(
        const AssetRegistry& registry,
        const std::filesystem::path& folder);
    [[nodiscard]] EditorIcon IconForAssetType(AssetType type) noexcept;
}
