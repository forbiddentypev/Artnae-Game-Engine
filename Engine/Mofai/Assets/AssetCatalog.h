#pragma once

#include "Asset.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Mofai
{
    struct AssetInfo
    {
        std::filesystem::path RelativePath;
        AssetType Type = AssetType::Unknown;
        std::uintmax_t Size = 0;
    };

    struct AssetIgnoreRules
    {
        // Directory names compared case-insensitively at any depth below the scan root.
        std::vector<std::string> IgnoredDirectoryNames{
            ".mofai",
            ".build",
            ".artnae", // Legacy Artnae project metadata directory.

            ".git",
            ".svn",
            ".hg",
            "build",
            "bin",
            "obj"
        };
        bool IgnoreHiddenEntries = true;
        // File extensions compared case-insensitively at any depth below the scan root.
        // Project files are metadata rather than assets.
        std::vector<std::string> IgnoredFileExtensions{
            ".mofai",
            ".art" // Legacy Artnae project files.
        };
    };

    // A read-only index of files below a project asset root. Returned paths are relative to that root.
    class AssetCatalog
    {
    public:
        AssetCatalog() = default;
        explicit AssetCatalog(AssetIgnoreRules ignoreRules) : m_IgnoreRules(std::move(ignoreRules)) {}

        [[nodiscard]] bool Scan(const std::filesystem::path& root, std::string* error = nullptr);
        [[nodiscard]] bool Scan(
            const std::filesystem::path& root,
            const AssetIgnoreRules& ignoreRules,
            std::string* error = nullptr);
        void Clear() noexcept;

        void SetIgnoreRules(AssetIgnoreRules ignoreRules) noexcept { m_IgnoreRules = std::move(ignoreRules); }
        [[nodiscard]] const AssetIgnoreRules& GetIgnoreRules() const noexcept { return m_IgnoreRules; }

        [[nodiscard]] const std::filesystem::path& GetRoot() const noexcept { return m_Root; }
        [[nodiscard]] std::span<const AssetInfo> GetAssets() const noexcept { return m_Assets; }
        [[nodiscard]] const AssetInfo* Find(const std::filesystem::path& relativePath) const;

    private:
        std::filesystem::path m_Root;
        std::vector<AssetInfo> m_Assets;
        AssetIgnoreRules m_IgnoreRules{};
    };
}
