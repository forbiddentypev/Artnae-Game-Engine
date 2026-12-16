#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace Artnae
{
    enum class AssetType
    {
        Unknown,
        Scene,
        Shader,
        Material,
        Texture,
        Model,
        Audio,
        Font,
        Script
    };

    struct AssetInfo
    {
        std::filesystem::path RelativePath;
        AssetType Type = AssetType::Unknown;
        std::uintmax_t Size = 0;
    };

    // A read-only index of files below a project asset root. Returned paths are relative to that root.
    class AssetCatalog
    {
    public:
        [[nodiscard]] bool Scan(const std::filesystem::path& root, std::string* error = nullptr);
        void Clear() noexcept;

        [[nodiscard]] const std::filesystem::path& GetRoot() const noexcept { return m_Root; }
        [[nodiscard]] std::span<const AssetInfo> GetAssets() const noexcept { return m_Assets; }
        [[nodiscard]] const AssetInfo* Find(const std::filesystem::path& relativePath) const;

    private:
        std::filesystem::path m_Root;
        std::vector<AssetInfo> m_Assets;
    };
}
