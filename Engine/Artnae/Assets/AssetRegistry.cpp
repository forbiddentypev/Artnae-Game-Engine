#include "AssetRegistry.h"

#include "AssetHash.h"

#include <algorithm>
#include <cstdint>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace Artnae
{
    namespace
    {
        struct ScannedAsset
        {
            AssetInfo Info;
            std::int64_t LastWriteMarker = 0;
            std::uint64_t ContentHash = 0;
            AssetId Id;
            const AssetRecord* Previous = nullptr;
        };

        std::string PathKey(const std::filesystem::path& path)
        {
            return path.generic_string();
        }

        std::string ContentKey(std::uintmax_t size, std::uint64_t hash)
        {
            return std::to_string(size) + ":" + FormatContentHash(hash);
        }

        bool GetLastWriteMarker(const std::filesystem::path& path, std::int64_t& outMarker, std::string* error)
        {
            std::error_code filesystemError;
            const auto writeTime = std::filesystem::last_write_time(path, filesystemError);
            if (filesystemError)
            {
                if (error)
                {
                    *error = "Could not read the last-write time for asset " + path.string() +
                        ": " + filesystemError.message();
                }
                return false;
            }
            outMarker = static_cast<std::int64_t>(writeTime.time_since_epoch().count());
            return true;
        }

        bool RecordsEqual(const AssetRecord& left, const AssetRecord& right)
        {
            return left.Id == right.Id &&
                PathKey(left.RelativePath) == PathKey(right.RelativePath) &&
                left.Type == right.Type &&
                left.Size == right.Size &&
                left.ContentHash == right.ContentHash &&
                left.LastWriteMarker == right.LastWriteMarker &&
                left.Dependencies == right.Dependencies;
        }

        bool IsPathInsideRoot(const std::filesystem::path& root, const std::filesystem::path& candidate)
        {
            const std::filesystem::path relative = candidate.lexically_relative(root);
            if (relative.empty() || relative.is_absolute())
                return false;
            for (const auto& component : relative)
            {
                if (component == "..")
                    return false;
            }
            return true;
        }
    }

    bool AssetRegistry::ResolveLocation(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& databasePath,
        std::filesystem::path& outRoot,
        std::filesystem::path& outDatabasePath,
        std::string* error)
    {
        if (error)
            error->clear();
        if (projectRoot.empty())
        {
            if (error)
                *error = "Project root cannot be empty.";
            return false;
        }
        if (databasePath.empty())
        {
            if (error)
                *error = "Asset database path cannot be empty.";
            return false;
        }

        std::error_code filesystemError;
        const auto canonicalRoot = std::filesystem::canonical(projectRoot, filesystemError);
        if (filesystemError || !std::filesystem::is_directory(canonicalRoot, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Project root is not an accessible directory: " + projectRoot.string();
            return false;
        }

        std::filesystem::path resolvedDatabase = databasePath;
        if (resolvedDatabase.is_relative())
            resolvedDatabase = canonicalRoot / resolvedDatabase;
        resolvedDatabase = resolvedDatabase.lexically_normal();
        if (resolvedDatabase.filename().empty())
        {
            if (error)
                *error = "Asset database path must name a file: " + databasePath.string();
            return false;
        }

        outRoot = canonicalRoot;
        outDatabasePath = resolvedDatabase;
        return true;
    }

    bool AssetRegistry::Initialize(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& databasePath,
        std::string* error)
    {
        std::filesystem::path resolvedRoot;
        std::filesystem::path resolvedDatabase;
        if (!ResolveLocation(projectRoot, databasePath, resolvedRoot, resolvedDatabase, error))
            return false;

        m_Root = std::move(resolvedRoot);
        m_DatabasePath = std::move(resolvedDatabase);
        m_Database.Clear();
        m_Warnings.clear();
        m_Initialized = true;
        m_Dirty = false;
        if (error)
            error->clear();
        return true;
    }

    bool AssetRegistry::Load(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& databasePath,
        std::string* error,
        AssetRegistryLoadStatus* outStatus)
    {
        if (outStatus)
            *outStatus = AssetRegistryLoadStatus::Error;

        std::filesystem::path resolvedRoot;
        std::filesystem::path resolvedDatabase;
        if (!ResolveLocation(projectRoot, databasePath, resolvedRoot, resolvedDatabase, error))
            return false;

        AssetDatabase loadedDatabase;
        std::error_code filesystemError;
        const bool exists = std::filesystem::exists(resolvedDatabase, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not inspect the asset database path: " + filesystemError.message();
            return false;
        }
        if (exists)
        {
            const bool isRegularFile = std::filesystem::is_regular_file(resolvedDatabase, filesystemError);
            if (filesystemError || !isRegularFile)
            {
                if (error)
                    *error = "Asset database path is not a regular file: " + resolvedDatabase.string();
                return false;
            }
            AssetDatabaseLoadStatus databaseStatus = AssetDatabaseLoadStatus::Error;
            if (!loadedDatabase.Load(resolvedDatabase, error, &databaseStatus))
            {
                if (outStatus)
                {
                    if (databaseStatus == AssetDatabaseLoadStatus::Corrupt)
                        *outStatus = AssetRegistryLoadStatus::CorruptDatabase;
                    else if (databaseStatus == AssetDatabaseLoadStatus::UnsupportedVersion)
                        *outStatus = AssetRegistryLoadStatus::UnsupportedDatabaseVersion;
                    else
                        *outStatus = AssetRegistryLoadStatus::Error;
                }
                return false;
            }
        }

        m_Root = std::move(resolvedRoot);
        m_DatabasePath = std::move(resolvedDatabase);
        m_Database = std::move(loadedDatabase);
        m_Warnings.clear();
        m_Initialized = true;
        m_Dirty = false;
        if (error)
            error->clear();
        if (outStatus)
            *outStatus = AssetRegistryLoadStatus::Success;
        return true;
    }

    bool AssetRegistry::Scan(std::string* error)
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            if (error)
                *error = "Asset registry is not initialized with a project location.";
            return false;
        }

        AssetCatalog catalog(m_IgnoreRules);
        std::string catalogError;
        if (!catalog.Scan(m_Root, &catalogError))
        {
            if (error)
                *error = catalogError;
            return false;
        }

        std::unordered_map<std::string, const AssetRecord*> previousByPath;
        previousByPath.reserve(m_Database.GetRecordCount());
        for (const AssetRecord& record : m_Database.GetRecords())
            previousByPath.emplace(PathKey(record.RelativePath), &record);

        std::vector<ScannedAsset> scanned;
        scanned.reserve(catalog.GetAssets().size());
        for (const AssetInfo& info : catalog.GetAssets())
        {
            const std::filesystem::path normalizedRelative = NormalizeAssetRelativePath(info.RelativePath);
            if (!ValidateAssetRelativePath(normalizedRelative, &catalogError))
            {
                if (error)
                    *error = "Asset scan produced an invalid relative path: " + catalogError;
                return false;
            }

            ScannedAsset entry;
            entry.Info = info;
            entry.Info.RelativePath = normalizedRelative;
            const std::filesystem::path absolutePath = m_Root / normalizedRelative;
            if (!GetLastWriteMarker(absolutePath, entry.LastWriteMarker, &catalogError))
            {
                if (error)
                    *error = catalogError;
                return false;
            }

            const auto previousFound = previousByPath.find(PathKey(normalizedRelative));
            if (previousFound != previousByPath.end())
            {
                entry.Previous = previousFound->second;
                entry.Id = entry.Previous->Id;
                entry.Info.Type = ClassifyAssetType(normalizedRelative);
                if (entry.Previous->Size == info.Size &&
                    entry.Previous->LastWriteMarker == entry.LastWriteMarker)
                {
                    entry.ContentHash = entry.Previous->ContentHash;
                }
                else if (!HashFile(absolutePath, entry.ContentHash, &catalogError))
                {
                    if (error)
                        *error = "Could not hash asset " + normalizedRelative.generic_string() + ": " + catalogError;
                    return false;
                }
            }
            else
            {
                entry.Info.Type = ClassifyAssetType(normalizedRelative);
                if (!HashFile(absolutePath, entry.ContentHash, &catalogError))
                {
                    if (error)
                        *error = "Could not hash asset " + normalizedRelative.generic_string() + ": " + catalogError;
                    return false;
                }
            }
            scanned.push_back(std::move(entry));
        }

        // Reconcile GUIDs. Existing paths keep their GUID. External moves are recovered only when a
        // (size, content hash) bucket has exactly one missing old record and one new file.
        std::unordered_set<std::string> currentPaths;
        currentPaths.reserve(scanned.size());
        std::unordered_set<AssetId> usedIds;
        std::unordered_set<AssetId> allPreviousIds;
        for (const ScannedAsset& entry : scanned)
        {
            currentPaths.insert(PathKey(entry.Info.RelativePath));
            if (entry.Previous)
                usedIds.insert(entry.Id);
        }
        std::unordered_map<std::string, std::vector<const AssetRecord*>> removedByContent;
        for (const AssetRecord& record : m_Database.GetRecords())
        {
            allPreviousIds.insert(record.Id);
            if (!currentPaths.contains(PathKey(record.RelativePath)))
                removedByContent[ContentKey(record.Size, record.ContentHash)].push_back(&record);
        }

        std::unordered_map<std::string, std::vector<std::size_t>> newByContent;
        for (std::size_t index = 0; index < scanned.size(); ++index)
        {
            if (!scanned[index].Previous)
            {
                newByContent[ContentKey(scanned[index].Info.Size, scanned[index].ContentHash)]
                    .push_back(index);
            }
        }

        for (const auto& [contentKey, newIndices] : newByContent)
        {
            const auto removedFound = removedByContent.find(contentKey);
            if (removedFound != removedByContent.end() &&
                removedFound->second.size() == 1 &&
                newIndices.size() == 1)
            {
                const AssetId recoveredId = removedFound->second.front()->Id;
                if (!usedIds.contains(recoveredId))
                {
                    ScannedAsset& entry = scanned[newIndices.front()];
                    entry.Id = recoveredId;
                    usedIds.insert(recoveredId);
                    continue;
                }
            }

            for (const std::size_t index : newIndices)
            {
                AssetId freshId;
                do
                {
                    freshId = AssetId::Generate();
                } while (usedIds.contains(freshId) || allPreviousIds.contains(freshId));
                scanned[index].Id = freshId;
                usedIds.insert(freshId);
            }
        }

        AssetDatabase nextDatabase;
        for (const ScannedAsset& entry : scanned)
        {
            AssetRecord record{
                .Id = entry.Id,
                .RelativePath = entry.Info.RelativePath,
                .Type = entry.Info.Type,
                .Size = entry.Info.Size,
                .ContentHash = entry.ContentHash,
                .LastWriteMarker = entry.LastWriteMarker,
                .Dependencies = {}
            };
            std::string addError;
            if (!nextDatabase.AddRecord(std::move(record), &addError))
            {
                if (error)
                    *error = "Asset scan reconciliation failed: " + addError;
                return false;
            }
        }

        std::vector<std::string> warnings;
        for (std::size_t index = 0; index < nextDatabase.GetRecordCount(); ++index)
        {
            const AssetId assetId = nextDatabase.GetRecords()[index].Id;
            const std::filesystem::path relativePath = nextDatabase.GetRecords()[index].RelativePath;
            const AssetType assetType = nextDatabase.GetRecords()[index].Type;

            AssetImportResult importResult;
            std::string importError;
            if (!m_Importer.Import(m_Root, relativePath, assetType, importResult, &importError))
            {
                if (error)
                    *error = "Asset import failed for " + relativePath.generic_string() + ": " + importError;
                return false;
            }

            std::vector<AssetId> dependencies;
            for (const std::filesystem::path& dependencyPath : importResult.Dependencies)
            {
                const AssetRecord* target = nextDatabase.FindByPath(dependencyPath);
                if (!target)
                {
                    warnings.push_back("Missing dependency: " + dependencyPath.generic_string() +
                        " referenced by " + relativePath.generic_string());
                    continue;
                }
                if (target->Id == assetId)
                {
                    warnings.push_back("Asset references itself: " + relativePath.generic_string() +
                        " (" + dependencyPath.generic_string() + ")");
                    continue;
                }
                if (std::find(dependencies.begin(), dependencies.end(), target->Id) == dependencies.end())
                    dependencies.push_back(target->Id);
            }

            std::string dependencyError;
            if (!nextDatabase.SetDependencies(assetId, std::move(dependencies), &dependencyError))
            {
                if (error)
                    *error = "Asset dependency update failed for " + relativePath.generic_string() +
                        ": " + dependencyError;
                return false;
            }
        }

        bool changed = m_Database.GetRecordCount() != nextDatabase.GetRecordCount();
        if (!changed)
        {
            for (const AssetRecord& record : nextDatabase.GetRecords())
            {
                const AssetRecord* previous = m_Database.Find(record.Id);
                if (!previous || !RecordsEqual(*previous, record))
                {
                    changed = true;
                    break;
                }
            }
        }

        m_Database = std::move(nextDatabase);
        m_Warnings = std::move(warnings);
        if (changed)
            m_Dirty = true;
        return true;
    }

    bool AssetRegistry::Save(std::string* error)
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            if (error)
                *error = "Asset registry is not initialized with a project location.";
            return false;
        }
        if (!m_Database.Save(m_DatabasePath, error))
            return false;
        m_Dirty = false;
        return true;
    }

    void AssetRegistry::Clear() noexcept
    {
        m_Root.clear();
        m_DatabasePath.clear();
        m_Database.Clear();
        m_Warnings.clear();
        m_Initialized = false;
        m_Dirty = false;
    }

    bool AssetRegistry::MoveAsset(
        const AssetId& assetId,
        const std::filesystem::path& newRelativePath,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            if (error)
                *error = "Asset registry is not initialized with a project location.";
            return false;
        }

        const AssetRecord* current = m_Database.Find(assetId);
        if (!current)
        {
            if (error)
                *error = "Asset does not exist in the registry: " + assetId.ToString();
            return false;
        }

        std::string validationError;
        if (!ValidateAssetRelativePath(newRelativePath, &validationError))
        {
            if (error)
                *error = validationError;
            return false;
        }
        const std::filesystem::path targetRelative = NormalizeAssetRelativePath(newRelativePath);
        const std::filesystem::path sourceRelative = current->RelativePath;
        if (PathKey(targetRelative) == PathKey(sourceRelative))
            return true;

        if (const AssetRecord* collision = m_Database.FindByPath(targetRelative))
        {
            if (collision->Id != assetId)
            {
                if (error)
                    *error = "An asset already exists at the target path: " + targetRelative.generic_string();
                return false;
            }
        }

        const std::filesystem::path sourceAbsolute = m_Root / sourceRelative;
        const std::filesystem::path targetAbsolute = m_Root / targetRelative;

        std::error_code filesystemError;
        const std::filesystem::path weaklyCanonicalTarget =
            std::filesystem::weakly_canonical(targetAbsolute, filesystemError);
        if (filesystemError || !IsPathInsideRoot(m_Root, weaklyCanonicalTarget))
        {
            if (error)
                *error = "Target asset path escapes the project root: " + targetRelative.generic_string();
            return false;
        }

        const bool sourceExists = std::filesystem::is_regular_file(sourceAbsolute, filesystemError);
        if (filesystemError || !sourceExists)
        {
            if (error)
                *error = "Source asset file does not exist: " + sourceRelative.generic_string();
            return false;
        }

        filesystemError.clear();
        const bool targetExists = std::filesystem::exists(targetAbsolute, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not inspect the target asset path: " + filesystemError.message();
            return false;
        }
        if (targetExists)
        {
            if (error)
                *error = "Target asset path already exists and will not be overwritten: " +
                    targetRelative.generic_string();
            return false;
        }

        const std::filesystem::path targetParent = targetAbsolute.parent_path();
        if (!targetParent.empty())
        {
            std::filesystem::create_directories(targetParent, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not create the target asset directory: " + filesystemError.message();
                return false;
            }
        }

        filesystemError.clear();
        std::filesystem::rename(sourceAbsolute, targetAbsolute, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not move asset file: " + filesystemError.message();
            return false;
        }

        auto rollbackAndFail = [&](std::string failureMessage) -> bool {
            std::error_code rollbackError;
            std::filesystem::rename(targetAbsolute, sourceAbsolute, rollbackError);
            if (rollbackError)
                failureMessage += " Additionally failed to restore the source file: " + rollbackError.message();
            if (error)
                *error = std::move(failureMessage);
            return false;
        };

        AssetDatabase nextDatabase = m_Database;
        AssetRecord* movedRecord = nextDatabase.Find(assetId);
        if (!movedRecord)
            return rollbackAndFail("Asset record disappeared during move.");

        movedRecord->RelativePath = targetRelative;
        movedRecord->Type = ClassifyAssetType(targetRelative);
        std::string writeMarkerError;
        if (!GetLastWriteMarker(targetAbsolute, movedRecord->LastWriteMarker, &writeMarkerError))
            return rollbackAndFail("Could not read the moved asset write time: " + writeMarkerError);

        std::vector<std::string> moveWarnings;
        for (const AssetRecord& dependent : nextDatabase.GetRecords())
        {
            if (dependent.Id == assetId)
                continue;
            if (std::find(dependent.Dependencies.begin(), dependent.Dependencies.end(), assetId) !=
                dependent.Dependencies.end())
            {
                moveWarnings.push_back(
                    "Asset moved from " + sourceRelative.generic_string() +
                    " to " + targetRelative.generic_string() +
                    "; dependent asset " + dependent.RelativePath.generic_string() +
                    " may still reference the old path.");
            }
        }
        if (movedRecord->Type == AssetType::Material &&
            sourceRelative.parent_path() != targetRelative.parent_path())
        {
            moveWarnings.push_back(
                "Material moved to " + targetRelative.generic_string() +
                "; relative dependency paths are not rewritten and will be revalidated on rescan.");
        }

        std::string saveError;
        if (!nextDatabase.Save(m_DatabasePath, &saveError))
            return rollbackAndFail("Could not save the asset database after move: " + saveError);

        m_Database = std::move(nextDatabase);
        m_Dirty = false;
        for (const std::string& warning : moveWarnings)
        {
            if (std::find(m_Warnings.begin(), m_Warnings.end(), warning) == m_Warnings.end())
                m_Warnings.push_back(warning);
        }
        return true;
    }

    bool AssetRegistry::RenameAsset(
        const AssetId& assetId,
        const std::filesystem::path& newFileName,
        std::string* error)
    {
        if (error)
            error->clear();
        if (newFileName.empty())
        {
            if (error)
                *error = "New asset name cannot be empty.";
            return false;
        }
        if (newFileName.is_absolute() || newFileName.has_root_name() ||
            newFileName.has_root_directory() || newFileName.has_parent_path())
        {
            if (error)
                *error = "New asset name must be a single file name, not a path.";
            return false;
        }
        const std::string nameText = newFileName.generic_string();
        if (nameText.find_first_of("/\\") != std::string::npos ||
            nameText == "." || nameText == "..")
        {
            if (error)
                *error = "New asset name must be a single file name without path separators.";
            return false;
        }

        const AssetRecord* record = m_Database.Find(assetId);
        if (!record)
        {
            if (error)
                *error = "Asset does not exist in the registry: " + assetId.ToString();
            return false;
        }
        return MoveAsset(assetId, record->RelativePath.parent_path() / newFileName, error);
    }

    std::vector<const AssetRecord*> AssetRegistry::GetDependents(const AssetId& assetId) const
    {
        std::vector<const AssetRecord*> dependents;
        for (const AssetRecord& record : m_Database.GetRecords())
        {
            if (std::find(record.Dependencies.begin(), record.Dependencies.end(), assetId) !=
                record.Dependencies.end())
            {
                dependents.push_back(&record);
            }
        }
        return dependents;
    }
}
