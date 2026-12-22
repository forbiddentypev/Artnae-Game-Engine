#include "AssetDatabase.h"

#include "AssetHash.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <string_view>
#include <system_error>

namespace Mofai
{
    namespace
    {
        constexpr std::string_view DatabaseHeader = "mofai_assets 1";
        constexpr std::string_view LegacyDatabaseHeader = "artnae_assets 1";
        constexpr std::string_view DatabaseHeaderPrefix = "mofai_assets ";
        constexpr std::string_view LegacyDatabaseHeaderPrefix = "artnae_assets ";

        void StripCarriageReturn(std::string& line)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
        }

        bool TakeToken(std::string_view& cursor, std::string_view& token)
        {
            if (cursor.empty())
                return false;
            const std::size_t separator = cursor.find(' ');
            if (separator == std::string_view::npos)
            {
                token = cursor;
                cursor = {};
                return true;
            }
            if (separator == 0)
                return false;
            token = cursor.substr(0, separator);
            cursor.remove_prefix(separator + 1);
            return true;
        }

        template <typename T>
        bool ParseInteger(std::string_view text, T& out) noexcept
        {
            if (text.empty())
                return false;
            const char* begin = text.data();
            const char* end = begin + text.size();
            const auto result = std::from_chars(begin, end, out);
            return result.ec == std::errc{} && result.ptr == end;
        }

        std::filesystem::path UniqueBackupPath(const std::filesystem::path& filePath)
        {
            std::error_code error;
            std::filesystem::path candidate = filePath;
            candidate += ".corrupt";
            if (!std::filesystem::exists(candidate, error) && !error)
                return candidate;
            for (std::size_t index = 1; index < 10000; ++index)
            {
                candidate = filePath;
                candidate += ".corrupt." + std::to_string(index);
                error.clear();
                if (!std::filesystem::exists(candidate, error) && !error)
                    return candidate;
            }
            return candidate;
        }
    }

    bool AssetDatabase::Load(
        const std::filesystem::path& filePath,
        std::string* error,
        AssetDatabaseLoadStatus* outStatus)
    {
        if (error)
            error->clear();
        if (outStatus)
            *outStatus = AssetDatabaseLoadStatus::Error;

        std::vector<AssetRecord> loadedRecords;
        bool corrupt = false;
        bool unsupportedVersion = false;
        std::string parseError;
        if (!ParseFile(filePath, loadedRecords, corrupt, unsupportedVersion, parseError))
        {
            if (outStatus)
            {
                *outStatus = unsupportedVersion
                    ? AssetDatabaseLoadStatus::UnsupportedVersion
                    : (corrupt ? AssetDatabaseLoadStatus::Corrupt : AssetDatabaseLoadStatus::Error);
            }
            if (corrupt)
            {
                const std::filesystem::path backupPath = UniqueBackupPath(filePath);
                std::error_code backupError;
                std::filesystem::copy_file(filePath, backupPath, std::filesystem::copy_options::none, backupError);
                if (backupError)
                {
                    if (error)
                    {
                        *error = parseError + " Failed to back up the corrupt database (" +
                            backupPath.string() + "): " + backupError.message();
                    }
                }
                else if (error)
                {
                    *error = parseError + " Backed up corrupt database to: " + backupPath.string();
                }
            }
            else if (error)
            {
                *error = parseError;
            }
            return false;
        }

        m_Records = std::move(loadedRecords);
        if (outStatus)
            *outStatus = AssetDatabaseLoadStatus::Success;
        return true;
    }

    bool AssetDatabase::Save(const std::filesystem::path& filePath, std::string* error) const
    {
        if (error)
            error->clear();
        if (filePath.empty() || filePath.filename().empty())
        {
            if (error)
                *error = "Asset database path must name a file.";
            return false;
        }

        std::vector<const AssetRecord*> orderedRecords;
        orderedRecords.reserve(m_Records.size());
        for (const AssetRecord& record : m_Records)
        {
            std::string validationError;
            if (!ValidateRecord(record, &validationError))
            {
                if (error)
                    *error = "Cannot save invalid asset record: " + validationError;
                return false;
            }
            orderedRecords.push_back(&record);
        }
        std::sort(orderedRecords.begin(), orderedRecords.end(),
            [](const AssetRecord* left, const AssetRecord* right) {
                return left->RelativePath.generic_string() < right->RelativePath.generic_string();
            });

        for (std::size_t index = 0; index < orderedRecords.size(); ++index)
        {
            for (std::size_t other = index + 1; other < orderedRecords.size(); ++other)
            {
                if (orderedRecords[index]->Id == orderedRecords[other]->Id)
                {
                    if (error)
                        *error = "Cannot save asset database with duplicate asset IDs.";
                    return false;
                }
                if (orderedRecords[index]->RelativePath.generic_string() ==
                    orderedRecords[other]->RelativePath.generic_string())
                {
                    if (error)
                        *error = "Cannot save asset database with duplicate asset paths.";
                    return false;
                }
            }
        }

        const std::filesystem::path parent = filePath.parent_path();
        if (!parent.empty())
        {
            std::error_code directoryError;
            std::filesystem::create_directories(parent, directoryError);
            if (directoryError)
            {
                if (error)
                    *error = "Could not create the asset database directory: " + directoryError.message();
                return false;
            }
        }

        std::filesystem::path temporaryPath = filePath;
        temporaryPath += ".tmp";

        {
            std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                if (error)
                    *error = "Could not open temporary asset database for writing: " + temporaryPath.string();
                return false;
            }
            stream << DatabaseHeader << '\n';
            for (const AssetRecord* record : orderedRecords)
            {
                stream << "asset " << record->Id.ToString() << ' '
                       << AssetTypeToString(record->Type) << ' '
                       << record->Size << ' '
                       << FormatContentHash(record->ContentHash) << ' '
                       << record->LastWriteMarker << ' '
                       << record->RelativePath.generic_string() << '\n';
                for (const AssetId& dependency : record->Dependencies)
                    stream << "dep " << record->Id.ToString() << ' ' << dependency.ToString() << '\n';
            }
            stream.flush();
            if (!stream.good())
            {
                stream.close();
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Failed while writing the asset database temporary file.";
                return false;
            }
        }

        std::error_code existsError;
        const bool targetExists = std::filesystem::exists(filePath, existsError);
        if (existsError)
        {
            std::error_code removeError;
            std::filesystem::remove(temporaryPath, removeError);
            if (error)
                *error = "Could not inspect the existing asset database: " + existsError.message();
            return false;
        }
        if (targetExists)
        {
            std::filesystem::path backupPath = filePath;
            backupPath += ".bak";
            std::error_code backupError;
            std::filesystem::copy_file(
                filePath, backupPath, std::filesystem::copy_options::overwrite_existing, backupError);
            if (backupError)
            {
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Could not back up the existing asset database: " + backupError.message();
                return false;
            }
        }

#ifdef _WIN32
        if (targetExists)
        {
            std::error_code removeTargetError;
            std::filesystem::remove(filePath, removeTargetError);
            if (removeTargetError)
            {
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Could not replace the asset database: " + removeTargetError.message();
                return false;
            }
        }
#endif
        std::error_code replaceError;
        std::filesystem::rename(temporaryPath, filePath, replaceError);
        if (replaceError)
        {
            std::error_code removeError;
            std::filesystem::remove(temporaryPath, removeError);
            if (error)
                *error = "Could not replace the asset database: " + replaceError.message();
            return false;
        }
        return true;
    }

    void AssetDatabase::Clear() noexcept
    {
        m_Records.clear();
    }

    bool AssetDatabase::AddRecord(AssetRecord record, std::string* error)
    {
        if (error)
            error->clear();
        std::string validationError;
        if (!ValidateRecord(record, &validationError))
        {
            if (error)
                *error = validationError;
            return false;
        }

        record.RelativePath = NormalizeAssetRelativePath(record.RelativePath);
        if (Find(record.Id))
        {
            if (error)
                *error = "Asset ID already exists in the database: " + record.Id.ToString();
            return false;
        }
        if (FindByPath(record.RelativePath))
        {
            if (error)
                *error = "Asset path already exists in the database: " + record.RelativePath.generic_string();
            return false;
        }
        m_Records.push_back(std::move(record));
        return true;
    }

    bool AssetDatabase::AddDependency(
        const AssetId& assetId,
        const AssetId& dependencyId,
        std::string* error)
    {
        if (error)
            error->clear();
        AssetRecord* record = Find(assetId);
        if (!record)
        {
            if (error)
                *error = "Asset does not exist in the database: " + assetId.ToString();
            return false;
        }
        if (!dependencyId.IsValid())
        {
            if (error)
                *error = "Dependency ID is invalid.";
            return false;
        }
        if (assetId == dependencyId)
        {
            if (error)
                *error = "An asset cannot depend on itself: " + assetId.ToString();
            return false;
        }
        if (std::find(record->Dependencies.begin(), record->Dependencies.end(), dependencyId) !=
            record->Dependencies.end())
        {
            if (error)
                *error = "Dependency edge already exists.";
            return false;
        }
        record->Dependencies.push_back(dependencyId);
        return true;
    }

    bool AssetDatabase::SetDependencies(
        const AssetId& assetId,
        std::vector<AssetId> dependencies,
        std::string* error)
    {
        if (error)
            error->clear();
        AssetRecord* record = Find(assetId);
        if (!record)
        {
            if (error)
                *error = "Asset does not exist in the database: " + assetId.ToString();
            return false;
        }
        for (std::size_t index = 0; index < dependencies.size(); ++index)
        {
            const AssetId& dependency = dependencies[index];
            if (!dependency.IsValid())
            {
                if (error)
                    *error = "Dependency ID is invalid.";
                return false;
            }
            if (dependency == assetId)
            {
                if (error)
                    *error = "An asset cannot depend on itself: " + assetId.ToString();
                return false;
            }
            for (std::size_t other = 0; other < index; ++other)
            {
                if (dependencies[other] == dependency)
                {
                    if (error)
                        *error = "Duplicate dependency ID: " + dependency.ToString();
                    return false;
                }
            }
        }
        record->Dependencies = std::move(dependencies);
        return true;
    }

    AssetRecord* AssetDatabase::Find(const AssetId& id) noexcept
    {
        for (AssetRecord& record : m_Records)
        {
            if (record.Id == id)
                return &record;
        }
        return nullptr;
    }

    const AssetRecord* AssetDatabase::Find(const AssetId& id) const noexcept
    {
        for (const AssetRecord& record : m_Records)
        {
            if (record.Id == id)
                return &record;
        }
        return nullptr;
    }

    const AssetRecord* AssetDatabase::FindByPath(const std::filesystem::path& relativePath) const noexcept
    {
        if (!ValidateAssetRelativePath(relativePath))
            return nullptr;
        const std::string key = NormalizeAssetRelativePath(relativePath).generic_string();
        for (const AssetRecord& record : m_Records)
        {
            if (record.RelativePath.generic_string() == key)
                return &record;
        }
        return nullptr;
    }

    bool AssetDatabase::ParseFile(
        const std::filesystem::path& filePath,
        std::vector<AssetRecord>& outRecords,
        bool& outCorrupt,
        bool& outUnsupportedVersion,
        std::string& outError) const
    {
        outCorrupt = false;
        outUnsupportedVersion = false;
        outRecords.clear();

        std::ifstream stream(filePath, std::ios::binary);
        if (!stream)
        {
            outError = "Asset database file could not be opened: " + filePath.string();
            return false;
        }

        std::string line;
        if (!std::getline(stream, line))
        {
            outCorrupt = true;
            outError = "Asset database is empty or unreadable: " + filePath.string();
            return false;
        }
        StripCarriageReturn(line);
        if (line != DatabaseHeader && line != LegacyDatabaseHeader)
        {
            const std::string_view prefix = line.rfind(DatabaseHeaderPrefix, 0) == 0
                ? DatabaseHeaderPrefix
                : LegacyDatabaseHeaderPrefix;
            if (line.rfind(prefix, 0) == 0)
            {
                std::uint64_t version = 0;
                if (ParseInteger(std::string_view{line}.substr(prefix.size()), version) &&
                    version != FormatVersion)
                {
                    outCorrupt = false;
                    outUnsupportedVersion = true;
                    outError = "Unsupported asset database format version: " + std::to_string(version);
                    return false;
                }
            }
            outCorrupt = true;
            outError = "Invalid asset database header in: " + filePath.string();
            return false;
        }

        std::vector<AssetRecord> parsed;
        std::size_t lineNumber = 1;
        while (std::getline(stream, line))
        {
            ++lineNumber;
            StripCarriageReturn(line);
            if (line.empty())
            {
                outCorrupt = true;
                outError = "Malformed asset database line " + std::to_string(lineNumber) + ": empty line.";
                return false;
            }

            if (line.rfind("asset ", 0) == 0)
            {
                std::string_view cursor = std::string_view{line}.substr(6);
                std::string_view idToken;
                std::string_view typeToken;
                std::string_view sizeToken;
                std::string_view hashToken;
                std::string_view markerToken;
                if (!TakeToken(cursor, idToken) || !TakeToken(cursor, typeToken) ||
                    !TakeToken(cursor, sizeToken) || !TakeToken(cursor, hashToken) ||
                    !TakeToken(cursor, markerToken))
                {
                    outCorrupt = true;
                    outError = "Malformed asset record on line " + std::to_string(lineNumber) +
                        ": expected GUID, type, size, hash, write marker, and path.";
                    return false;
                }

                const std::optional<AssetId> id = AssetId::Parse(idToken);
                if (!id)
                {
                    outCorrupt = true;
                    outError = "Invalid asset GUID on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                const std::optional<AssetType> type = ParseAssetType(typeToken);
                if (!type)
                {
                    outCorrupt = true;
                    outError = "Invalid asset type on line " + std::to_string(lineNumber) + ".";
                    return false;
                }

                std::uintmax_t size = 0;
                if (!ParseInteger(sizeToken, size))
                {
                    outCorrupt = true;
                    outError = "Invalid asset size on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                const std::optional<std::uint64_t> hash = ParseContentHash(hashToken);
                if (!hash)
                {
                    outCorrupt = true;
                    outError = "Invalid content hash on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                std::int64_t lastWriteMarker = 0;
                if (!ParseInteger(markerToken, lastWriteMarker))
                {
                    outCorrupt = true;
                    outError = "Invalid write marker on line " + std::to_string(lineNumber) + ".";
                    return false;
                }

                if (cursor.empty())
                {
                    outCorrupt = true;
                    outError = "Missing asset path on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                if (cursor.front() == ' ')
                {
                    outCorrupt = true;
                    outError = "Asset paths cannot start with a space on line " +
                        std::to_string(lineNumber) + ".";
                    return false;
                }

                AssetRecord record{
                    .Id = *id,
                    .RelativePath = std::filesystem::path{std::string{cursor}},
                    .Type = *type,
                    .Size = size,
                    .ContentHash = *hash,
                    .LastWriteMarker = lastWriteMarker
                };
                if (!ValidateRecord(record, &outError))
                {
                    outCorrupt = true;
                    outError = "Invalid asset record on line " + std::to_string(lineNumber) + ": " + outError;
                    return false;
                }
                record.RelativePath = NormalizeAssetRelativePath(record.RelativePath);

                const bool duplicateId = std::any_of(parsed.begin(), parsed.end(),
                    [&record](const AssetRecord& existing) { return existing.Id == record.Id; });
                if (duplicateId)
                {
                    outCorrupt = true;
                    outError = "Duplicate asset GUID on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                const bool duplicatePath = std::any_of(parsed.begin(), parsed.end(),
                    [&record](const AssetRecord& existing) {
                        return existing.RelativePath.generic_string() == record.RelativePath.generic_string();
                    });
                if (duplicatePath)
                {
                    outCorrupt = true;
                    outError = "Duplicate asset path on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                parsed.push_back(std::move(record));
                continue;
            }

            if (line.rfind("dep ", 0) == 0)
            {
                std::string_view cursor = std::string_view{line}.substr(4);
                std::string_view sourceToken;
                std::string_view dependencyToken;
                if (!TakeToken(cursor, sourceToken) || !TakeToken(cursor, dependencyToken) || !cursor.empty())
                {
                    outCorrupt = true;
                    outError = "Malformed dependency record on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                const std::optional<AssetId> sourceId = AssetId::Parse(sourceToken);
                const std::optional<AssetId> dependencyId = AssetId::Parse(dependencyToken);
                if (!sourceId || !dependencyId)
                {
                    outCorrupt = true;
                    outError = "Invalid dependency GUID on line " + std::to_string(lineNumber) + ".";
                    return false;
                }
                auto source = std::find_if(parsed.begin(), parsed.end(),
                    [&sourceId](const AssetRecord& record) { return record.Id == *sourceId; });
                if (source == parsed.end())
                {
                    outCorrupt = true;
                    outError = "Dependency references an unknown asset on line " +
                        std::to_string(lineNumber) + ".";
                    return false;
                }
                if (*sourceId == *dependencyId ||
                    std::find(source->Dependencies.begin(), source->Dependencies.end(), *dependencyId) !=
                        source->Dependencies.end())
                {
                    outCorrupt = true;
                    outError = "Invalid or duplicate dependency edge on line " +
                        std::to_string(lineNumber) + ".";
                    return false;
                }
                source->Dependencies.push_back(*dependencyId);
                continue;
            }

            outCorrupt = true;
            outError = "Unknown asset database record on line " + std::to_string(lineNumber) + ".";
            return false;
        }

        if (!stream.eof())
        {
            outCorrupt = true;
            outError = "Failed while reading asset database: " + filePath.string();
            return false;
        }

        outRecords = std::move(parsed);
        return true;
    }

    bool AssetDatabase::ValidateRecord(const AssetRecord& record, std::string* error)
    {
        if (!record.Id.IsValid())
        {
            if (error)
                *error = "Asset record has an invalid or default ID.";
            return false;
        }
        if (!ValidateAssetRelativePath(record.RelativePath, error))
            return false;
        if (AssetTypeToString(record.Type) == "unknown" && record.Type != AssetType::Unknown)
        {
            if (error)
                *error = "Asset record has an unsupported asset type.";
            return false;
        }
        for (std::size_t index = 0; index < record.Dependencies.size(); ++index)
        {
            const AssetId& dependency = record.Dependencies[index];
            if (!dependency.IsValid())
            {
                if (error)
                    *error = "Asset record contains an invalid dependency ID.";
                return false;
            }
            if (dependency == record.Id)
            {
                if (error)
                    *error = "Asset record cannot depend on itself.";
                return false;
            }
            for (std::size_t other = 0; other < index; ++other)
            {
                if (record.Dependencies[other] == dependency)
                {
                    if (error)
                        *error = "Asset record contains a duplicate dependency ID.";
                    return false;
                }
            }
        }
        if (error)
            error->clear();
        return true;
    }
}
