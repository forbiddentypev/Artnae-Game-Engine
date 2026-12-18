#pragma once

#include "Asset.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Artnae
{
    enum class AssetDatabaseLoadStatus
    {
        Success,
        UnsupportedVersion,
        Corrupt,
        Error
    };

    // Versioned, line-oriented persistent asset metadata. Writes are atomic and keep a .bak recovery copy.
    class AssetDatabase
    {
    public:
        static constexpr std::uint32_t FormatVersion = 1;

        AssetDatabase() = default;

        // Loads and validates the database. On any failure the current in-memory records remain unchanged.
        // Missing files and unsupported format versions are reported without creating a backup.
        // Malformed/corrupt files are copied to a unique .corrupt backup path before returning false.
        // outStatus, when provided, reports the failure category (also distinguishes corrupt vs unsupported).
        [[nodiscard]] bool Load(
            const std::filesystem::path& filePath,
            std::string* error = nullptr,
            AssetDatabaseLoadStatus* outStatus = nullptr);

        // Writes the database atomically: a temporary file is flushed first, an existing valid file is kept
        // as <filePath>.bak, and the temporary file replaces the target only after both steps succeed.
        [[nodiscard]] bool Save(const std::filesystem::path& filePath, std::string* error = nullptr) const;

        void Clear() noexcept;

        [[nodiscard]] bool AddRecord(AssetRecord record, std::string* error = nullptr);
        [[nodiscard]] bool AddDependency(
            const AssetId& assetId,
            const AssetId& dependencyId,
            std::string* error = nullptr);
        [[nodiscard]] bool SetDependencies(
            const AssetId& assetId,
            std::vector<AssetId> dependencies,
            std::string* error = nullptr);

        [[nodiscard]] AssetRecord* Find(const AssetId& id) noexcept;
        [[nodiscard]] const AssetRecord* Find(const AssetId& id) const noexcept;
        [[nodiscard]] const AssetRecord* FindByPath(const std::filesystem::path& relativePath) const noexcept;
        [[nodiscard]] std::span<const AssetRecord> GetRecords() const noexcept { return m_Records; }
        [[nodiscard]] std::size_t GetRecordCount() const noexcept { return m_Records.size(); }

    private:
        [[nodiscard]] bool ParseFile(
            const std::filesystem::path& filePath,
            std::vector<AssetRecord>& outRecords,
            bool& outCorrupt,
            bool& outUnsupportedVersion,
            std::string& outError) const;
        [[nodiscard]] static bool ValidateRecord(const AssetRecord& record, std::string* error);

        std::vector<AssetRecord> m_Records;
    };
}
