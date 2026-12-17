#include "AssetCatalog.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace Artnae
{
    namespace
    {
        std::string LowercaseExtension(const std::filesystem::path& path)
        {
            std::string extension = path.extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
                return static_cast<char>(std::tolower(character));
            });
            return extension;
        }

        AssetType Classify(const std::filesystem::path& path)
        {
            const std::string extension = LowercaseExtension(path);
            if (extension == ".scene") return AssetType::Scene;
            if (extension == ".vert" || extension == ".frag" || extension == ".glsl") return AssetType::Shader;
            if (extension == ".artmat") return AssetType::Material;
            if (extension == ".png" || extension == ".jpg" || extension == ".jpeg" ||
                extension == ".bmp" || extension == ".tga" || extension == ".ppm") return AssetType::Texture;
            if (extension == ".obj" || extension == ".fbx" || extension == ".gltf" || extension == ".glb")
                return AssetType::Model;
            if (extension == ".wav" || extension == ".ogg" || extension == ".mp3") return AssetType::Audio;
            if (extension == ".ttf" || extension == ".otf") return AssetType::Font;
            if (extension == ".cpp" || extension == ".cxx" || extension == ".cc" ||
                extension == ".c" || extension == ".h" || extension == ".hpp" ||
                extension == ".hh" || extension == ".inl") return AssetType::Script;
            return AssetType::Unknown;
        }

        std::string PathKey(const std::filesystem::path& path)
        {
            return path.generic_string();
        }
    }

    bool AssetCatalog::Scan(const std::filesystem::path& root, std::string* error)
    {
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
            if (std::filesystem::is_symlink(status) || !std::filesystem::is_regular_file(status))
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
                .Type = Classify(entryPath),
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
