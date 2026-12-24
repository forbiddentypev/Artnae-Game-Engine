#include "AssetCatalog.h"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <system_error>

namespace Mofai
{
    namespace
    {
        std::string PathKey(const std::filesystem::path& path)
        {
            return path.generic_string();
        }

        bool EqualsIgnoreCase(std::string_view left, std::string_view right) noexcept
        {
            if (left.size() != right.size())
                return false;
            for (std::size_t index = 0; index < left.size(); ++index)
            {
                const auto leftCharacter = static_cast<unsigned char>(left[index]);
                const auto rightCharacter = static_cast<unsigned char>(right[index]);
                if (std::tolower(leftCharacter) != std::tolower(rightCharacter))
                    return false;
            }
            return true;
        }

        bool IsHiddenName(std::string_view name) noexcept
        {
            return !name.empty() && name.front() == '.';
        }

        bool IsIgnoredDirectory(std::string_view name, const AssetIgnoreRules& rules) noexcept
        {
            for (const std::string& ignored : rules.IgnoredDirectoryNames)
            {
                if (EqualsIgnoreCase(name, ignored))
                    return true;
            }
            return false;
        }

        bool EndsWithIgnoreCase(std::string_view value, std::string_view suffix) noexcept
        {
            if (value.size() < suffix.size())
                return false;
            return EqualsIgnoreCase(value.substr(value.size() - suffix.size()), suffix);
        }

        bool IsIgnoredFile(const std::filesystem::path& path, const AssetIgnoreRules& rules) noexcept
        {
            const std::string extension = path.extension().string();
            const std::string filename = path.filename().string();
            for (const std::string& ignored : rules.IgnoredFileExtensions)
            {
                if (EqualsIgnoreCase(extension, ignored))
                    return true;
                // Project-file backups such as Game.mofai.bak are metadata, not assets.
                if (EndsWithIgnoreCase(filename, ignored + ".bak"))
                    return true;
            }
            return false;
        }
    }

    bool AssetCatalog::Scan(const std::filesystem::path& root, std::string* error)
    {
        return Scan(root, m_IgnoreRules, error);
    }

    bool AssetCatalog::Scan(
        const std::filesystem::path& root,
        const AssetIgnoreRules& ignoreRules,
        std::string* error)
    {
        if (error)
            error->clear();

        std::error_code filesystemError;
        const auto canonicalRoot = std::filesystem::canonical(root, filesystemError);
        if (filesystemError || !std::filesystem::is_directory(canonicalRoot, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Asset root is not an accessible directory: " + root.string();
            return false;
        }

        std::vector<AssetInfo> scannedAssets;
        std::filesystem::recursive_directory_iterator iterator(
            canonicalRoot, std::filesystem::directory_options::skip_permission_denied, filesystemError);
        const std::filesystem::recursive_directory_iterator end;
        if (filesystemError)
        {
            if (error)
                *error = "Could not scan asset root: " + filesystemError.message();
            return false;
        }

        for (; iterator != end; iterator.increment(filesystemError))
        {
            if (filesystemError)
            {
                if (error)
                    *error = "Could not continue scanning assets: " + filesystemError.message();
                return false;
            }

            const auto entryPath = iterator->path();
            const auto status = iterator->symlink_status(filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not inspect asset: " + entryPath.string();
                return false;
            }
            if (std::filesystem::is_symlink(status))
                continue;

            const bool isDirectory = std::filesystem::is_directory(status);
            const std::string name = entryPath.filename().string();
            if (ignoreRules.IgnoreHiddenEntries && IsHiddenName(name))
            {
                if (isDirectory)
                    iterator.disable_recursion_pending();
                continue;
            }
            if (isDirectory)
            {
                if (IsIgnoredDirectory(name, ignoreRules))
                    iterator.disable_recursion_pending();
                continue;
            }
            if (!std::filesystem::is_regular_file(status))
                continue;
            if (IsIgnoredFile(entryPath, ignoreRules))
                continue;

            const auto size = std::filesystem::file_size(entryPath, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not read asset size: " + entryPath.string();
                return false;
            }
            scannedAssets.push_back(AssetInfo{
                .RelativePath = entryPath.lexically_relative(canonicalRoot),
                .Type = ClassifyAssetType(entryPath),
                .Size = size
            });
        }
        if (filesystemError)
        {
            if (error)
                *error = "Could not finish scanning assets: " + filesystemError.message();
            return false;
        }

        std::sort(scannedAssets.begin(), scannedAssets.end(), [](const AssetInfo& left, const AssetInfo& right) {
            return PathKey(left.RelativePath) < PathKey(right.RelativePath);
        });
        m_Root = canonicalRoot;
        m_Assets = std::move(scannedAssets);
        m_IgnoreRules = ignoreRules;
        if (error)
            error->clear();
        return true;
    }

    void AssetCatalog::Clear() noexcept
    {
        m_Assets.clear();
        m_Root.clear();
    }

    const AssetInfo* AssetCatalog::Find(const std::filesystem::path& relativePath) const
    {
        if (relativePath.empty() || relativePath.is_absolute())
            return nullptr;
        const auto normalized = relativePath.lexically_normal();
        for (const auto& part : normalized)
        {
            if (part == "..")
                return nullptr;
        }

        const std::string key = PathKey(normalized);
        const auto iterator = std::lower_bound(m_Assets.begin(), m_Assets.end(), key,
            [](const AssetInfo& asset, const std::string& searchKey) {
                return PathKey(asset.RelativePath) < searchKey;
            });
        return iterator != m_Assets.end() && PathKey(iterator->RelativePath) == key
            ? &*iterator
            : nullptr;
    }
}
