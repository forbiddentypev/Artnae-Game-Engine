#pragma once

#include "Asset.h"
#include "AssetCatalog.h"
#include "AssetDatabase.h"
#include "AssetImporter.h"

#include <filesystem>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace Artnae
{
    enum class AssetRegistryLoadStatus
    {
        Success,
        CorruptDatabase,
        UnsupportedDatabaseVersion,
        Error
    };

    // Live, persistent index of assets below a project root. Independent of Editor, UI, and OpenGL.
    class AssetRegistry
    {
    public:
        AssetRegistry() = default;
        explicit AssetRegistry(AssetIgnoreRules ignoreRules) : m_IgnoreRules(std::move(ignoreRules)) {}

        // Sets the project root/database path and starts with an empty in-memory database.
        [[nodiscard]] bool Initialize(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& databasePath,
            std::string* error = nullptr);

        // Sets the project root/database path and loads an existing database when present.
        // A missing database starts empty; malformed/unsupported databases are rejected without changing state.
        // outStatus, when provided, reports the failure category (corrupt vs unsupported vs other error).
        [[nodiscard]] bool Load(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& databasePath,
            std::string* error = nullptr,
            AssetRegistryLoadStatus* outStatus = nullptr);

        // Scans the project root, reconciles assets with existing records, extracts dependencies, and rebuilds
        // warnings. Transactional: on failure the previous index, warnings, and dirty state remain unchanged.
        [[nodiscard]] bool Scan(std::string* error = nullptr);

        // Saves the current database to the configured database path and clears the dirty flag on success.
        [[nodiscard]] bool Save(std::string* error = nullptr);

        void Clear() noexcept;

        // Moves/renames an asset inside the project root, preserves its GUID and dependency edges, updates the
        // type/path, reports affected dependents as warnings, and saves the database.
        [[nodiscard]] bool MoveAsset(
            const AssetId& assetId,
            const std::filesystem::path& newRelativePath,
            std::string* error = nullptr);

        // Renames an asset within its current parent directory. newFileName must be a single file name.
        [[nodiscard]] bool RenameAsset(
            const AssetId& assetId,
            const std::filesystem::path& newFileName,
            std::string* error = nullptr);

        [[nodiscard]] bool IsInitialized() const noexcept { return m_Initialized; }
        [[nodiscard]] bool IsDirty() const noexcept { return m_Dirty; }
        [[nodiscard]] const std::filesystem::path& GetRoot() const noexcept { return m_Root; }
        [[nodiscard]] const std::filesystem::path& GetDatabasePath() const noexcept { return m_DatabasePath; }

        [[nodiscard]] const AssetRecord* Find(const AssetId& id) const noexcept { return m_Database.Find(id); }
        [[nodiscard]] const AssetRecord* FindByPath(const std::filesystem::path& relativePath) const noexcept
        {
            return m_Database.FindByPath(relativePath);
        }
        [[nodiscard]] std::span<const AssetRecord> GetRecords() const noexcept { return m_Database.GetRecords(); }
        [[nodiscard]] std::vector<const AssetRecord*> GetDependents(const AssetId& assetId) const;
        [[nodiscard]] const std::vector<std::string>& GetWarnings() const noexcept { return m_Warnings; }
        [[nodiscard]] const AssetDatabase& GetDatabase() const noexcept { return m_Database; }

    private:
        [[nodiscard]] static bool ResolveLocation(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& databasePath,
            std::filesystem::path& outRoot,
            std::filesystem::path& outDatabasePath,
            std::string* error);

        std::filesystem::path m_Root;
        std::filesystem::path m_DatabasePath;
        AssetIgnoreRules m_IgnoreRules{};
        AssetImporter m_Importer;
        AssetDatabase m_Database;
        std::vector<std::string> m_Warnings;
        bool m_Initialized = false;
        bool m_Dirty = false;
    };
}
