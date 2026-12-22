#include "ResourceManager.h"

#include <Core/Logging/Logger.h>

#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <system_error>

namespace Mofai
{
    namespace
    {
        std::string Trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return value.substr(first, last - first + 1);
        }

        bool ReadTextFile(const std::filesystem::path& path, std::string& contents, std::string& error)
        {
            std::ifstream file(path, std::ios::binary);
            if (!file)
            {
                error = "Could not open file: " + path.string();
                return false;
            }
            std::ostringstream stream;
            stream << file.rdbuf();
            if (!file.good() && !file.eof())
            {
                error = "Could not read file: " + path.string();
                return false;
            }
            contents = stream.str();
            return true;
        }

        bool ParseTint(const std::string& value, Math::Vector4& tint)
        {
            std::string components = value;
            std::replace(components.begin(), components.end(), ',', ' ');
            std::istringstream values(components);
            std::string trailing;
            return static_cast<bool>(values >> tint.x >> tint.y >> tint.z >> tint.w) &&
                !(values >> trailing) && std::isfinite(tint.x) && std::isfinite(tint.y) &&
                std::isfinite(tint.z) && std::isfinite(tint.w);
        }

        bool LoadTextureFile(const std::filesystem::path& path, TextureData& texture, std::string& error)
        {
            texture = {};
            int width = 0;
            int height = 0;
            int channels = 0;
            stbi_uc* pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 4);
            if (!pixels)
            {
                const char* reason = stbi_failure_reason();
                error = "Could not load texture '" + path.string() + "': " + (reason ? reason : "unknown error");
                return false;
            }
            texture.Width = width;
            texture.Height = height;
            texture.Rgba.assign(pixels, pixels + static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
            stbi_image_free(pixels);
            if (!texture.IsValid())
            {
                error = "Texture '" + path.string() + "' has invalid dimensions or data.";
                return false;
            }
            return true;
        }

        bool LoadMaterialFile(const std::filesystem::path& path, MaterialData& material, std::string& error)
        {
            material = {};
            std::ifstream file(path);
            if (!file)
            {
                error = "Could not open material file: " + path.string();
                return false;
            }

            bool hasVertex = false;
            bool hasFragment = false;
            bool hasTint = false;
            bool hasTexture = false;
            std::filesystem::path vertexPath;
            std::filesystem::path fragmentPath;
            std::filesystem::path texturePath;
            const auto directory = path.parent_path();

            std::string line;
            std::size_t lineNumber = 0;
            while (std::getline(file, line))
            {
                ++lineNumber;
                line = Trim(std::move(line));
                if (line.empty() || line.starts_with('#'))
                    continue;
                const auto separator = line.find('=');
                if (separator == std::string::npos)
                {
                    error = "Expected key=value in " + path.string() + ":" + std::to_string(lineNumber);
                    return false;
                }
                const std::string key = Trim(line.substr(0, separator));
                const std::string value = Trim(line.substr(separator + 1));
                if (value.empty())
                {
                    error = "Empty material value in " + path.string() + ":" + std::to_string(lineNumber);
                    return false;
                }

                bool* seen = nullptr;
                if (key == "vertex")
                {
                    seen = &hasVertex;
                    vertexPath = directory / value;
                }
                else if (key == "fragment")
                {
                    seen = &hasFragment;
                    fragmentPath = directory / value;
                }
                else if (key == "texture")
                {
                    seen = &hasTexture;
                    texturePath = directory / value;
                }
                else if (key == "tint")
                {
                    seen = &hasTint;
                    if (!ParseTint(value, material.Tint))
                    {
                        error = "Tint must contain four finite numbers in " + path.string() + ":" +
                            std::to_string(lineNumber);
                        return false;
                    }
                }
                else
                {
                    error = "Unknown material property '" + key + "' in " + path.string() + ":" +
                        std::to_string(lineNumber);
                    return false;
                }
                if (*seen)
                {
                    error = "Duplicate material property '" + key + "' in " + path.string();
                    return false;
                }
                *seen = true;
            }

            if (!hasVertex || !hasFragment)
            {
                error = "Material file must specify vertex and fragment shader paths: " + path.string();
                return false;
            }
            if (!ReadTextFile(vertexPath, material.Shader.VertexSource, error) ||
                !ReadTextFile(fragmentPath, material.Shader.FragmentSource, error))
                return false;
            if (hasTexture)
            {
                auto texture = std::make_shared<TextureData>();
                if (!LoadTextureFile(texturePath, *texture, error))
                    return false;
                material.Texture = std::move(texture);
            }
            material.SourcePath = path;
            return true;
        }

        bool IsFragmentShaderPath(const std::filesystem::path& path)
        {
            const std::string name = path.filename().string();
            const std::string extension = path.extension().string();
            return extension == ".frag" || extension == ".fragment" ||
                name.find("frag") != std::string::npos;
        }
    }

    ResourceManager::ResourceManager() = default;

    ResourceManager::~ResourceManager()
    {
        Shutdown();
    }

    void ResourceManager::Initialize(AssetRegistry* registry, std::filesystem::path projectRoot)
    {
        Shutdown();
        m_Registry = registry;
        m_ProjectRoot = std::move(projectRoot);
        if (m_ProjectRoot.empty() && m_Registry && m_Registry->IsInitialized())
            m_ProjectRoot = m_Registry->GetRoot();
        m_LastError.clear();
        m_Initialized = true;
    }

    void ResourceManager::Shutdown()
    {
        std::vector<ResourceHandle> unloaded;
        unloaded.reserve(m_Entries.size());
        for (const auto& [id, entry] : m_Entries)
        {
            (void)id;
            unloaded.push_back(entry.Handle);
        }
        m_Entries.clear();
        m_KeyToId.clear();
        m_Initialized = false;
        for (const ResourceHandle handle : unloaded)
        {
            for (const auto& listener : m_UnloadListeners)
                listener(handle);
        }
    }

    void ResourceManager::AddUnloadListener(std::function<void(ResourceHandle)> listener)
    {
        if (listener)
            m_UnloadListeners.push_back(std::move(listener));
    }

    bool ResourceManager::IsLoaded(ResourceHandle handle) const noexcept
    {
        if (!handle)
            return false;
        const auto iterator = m_Entries.find(handle.Id);
        return iterator != m_Entries.end() && iterator->second.Handle.Type == handle.Type;
    }

    bool ResourceManager::Release(ResourceHandle handle)
    {
        if (!IsLoaded(handle))
            return false;
        auto iterator = m_Entries.find(handle.Id);
        if (iterator->second.RefCount > 1)
        {
            --iterator->second.RefCount;
            return true;
        }
        const std::string key = iterator->second.Key;
        m_KeyToId.erase(key);
        m_Entries.erase(iterator);
        for (const auto& listener : m_UnloadListeners)
            listener(handle);
        return true;
    }

    void ResourceManager::UnloadAll()
    {
        std::vector<ResourceHandle> unloaded;
        unloaded.reserve(m_Entries.size());
        for (const auto& [id, entry] : m_Entries)
        {
            (void)id;
            unloaded.push_back(entry.Handle);
        }
        m_Entries.clear();
        m_KeyToId.clear();
        for (const ResourceHandle handle : unloaded)
        {
            for (const auto& listener : m_UnloadListeners)
                listener(handle);
        }
    }

    std::size_t ResourceManager::GetLoadedCount(ResourceType type) const noexcept
    {
        std::size_t count = 0;
        for (const auto& [id, entry] : m_Entries)
        {
            (void)id;
            if (entry.Handle.Type == type)
                ++count;
        }
        return count;
    }

    void ResourceManager::Fail(std::string* error, const std::string& message)
    {
        m_LastError = message;
        if (error)
            *error = message;
        if (Logger::IsInitialized())
            Logger::CoreError(message);
    }

    std::string ResourceManager::TypePrefix(ResourceType type)
    {
        return std::string(ResourceTypeToString(type)) + "|";
    }

    std::string ResourceManager::NormalizePathKey(const std::filesystem::path& path)
    {
        std::error_code error;
        const auto canonical = std::filesystem::weakly_canonical(path, error);
        const auto normalized = error ? path.lexically_normal() : canonical;
        return normalized.generic_string();
    }

    bool ResourceManager::ExpectedAssetType(ResourceType type, AssetType& outType) noexcept
    {
        switch (type)
        {
            case ResourceType::Mesh: outType = AssetType::Model; return true;
            case ResourceType::Model: outType = AssetType::Model; return true;
            case ResourceType::Texture: outType = AssetType::Texture; return true;
            case ResourceType::Shader: outType = AssetType::Shader; return true;
            case ResourceType::Material: outType = AssetType::Material; return true;
            case ResourceType::AudioClip: outType = AssetType::Audio; return true;
            case ResourceType::Unknown: return false;
        }
        return false;
    }

    bool ResourceManager::ResolveAssetPath(
        const AssetId& assetId,
        std::filesystem::path& outPath,
        std::string* error) const
    {
        outPath.clear();
        if (!m_Registry)
        {
            if (error)
                *error = "No asset registry is available to resolve asset " + assetId.ToString() + ".";
            return false;
        }
        const AssetRecord* record = m_Registry->Find(assetId);
        if (!record)
        {
            if (error)
                *error = "Asset " + assetId.ToString() + " is not registered in the active project.";
            return false;
        }
        outPath = m_ProjectRoot.empty() ? record->RelativePath : m_ProjectRoot / record->RelativePath;
        if (error)
            error->clear();
        return true;
    }

    bool ResourceManager::LoadPayload(
        ResourceType type,
        const std::filesystem::path& absolutePath,
        std::shared_ptr<void>& outData,
        std::string& error)
    {
        switch (type)
        {
            case ResourceType::Mesh:
            {
                auto model = std::make_shared<ModelData>();
                if (!LoadModelFile(absolutePath, *model, &error))
                    return false;
                const std::size_t meshCount = model->Meshes.size() + model->SkinnedMeshes.size();
                if (meshCount == 0)
                {
                    error = "Model '" + absolutePath.string() + "' contains no renderable meshes.";
                    return false;
                }
                if (meshCount > 1)
                {
                    error = "Model '" + absolutePath.string() + "' contains " +
                        std::to_string(meshCount) + " meshes and cannot be loaded as a single MeshData resource; "
                        "load it as a complete ModelData resource instead.";
                    return false;
                }
                if (!model->Meshes.empty())
                    outData = std::make_shared<MeshData>(std::move(model->Meshes.front()));
                else
                    outData = std::make_shared<MeshData>(std::move(model->SkinnedMeshes.front().Mesh));
                return true;
            }
            case ResourceType::Texture:
            {
                auto texture = std::make_shared<TextureData>();
                if (!LoadTextureFile(absolutePath, *texture, error))
                    return false;
                outData = std::move(texture);
                return true;
            }
            case ResourceType::Shader:
            {
                auto shader = std::make_shared<ShaderData>();
                std::string source;
                if (!ReadTextFile(absolutePath, source, error))
                    return false;
                if (IsFragmentShaderPath(absolutePath))
                    shader->FragmentSource = std::move(source);
                else
                    shader->VertexSource = std::move(source);
                outData = std::move(shader);
                return true;
            }
            case ResourceType::Material:
            {
                auto material = std::make_shared<MaterialData>();
                if (!LoadMaterialFile(absolutePath, *material, error))
                    return false;
                if (!material->IsValid())
                {
                    error = "Material '" + absolutePath.string() + "' is missing shader sources.";
                    return false;
                }
                outData = std::move(material);
                return true;
            }
            case ResourceType::AudioClip:
            {
                auto audio = std::make_shared<AudioData>();
                if (!LoadWavFile(absolutePath, *audio, &error))
                    return false;
                if (!audio->IsValid())
                {
                    error = "Audio clip '" + absolutePath.string() + "' contains no valid samples.";
                    return false;
                }
                outData = std::move(audio);
                return true;
            }
            case ResourceType::Model:
            {
                auto model = std::make_shared<ModelData>();
                if (!LoadModelFile(absolutePath, *model, &error))
                    return false;
                outData = std::move(model);
                return true;
            }
            case ResourceType::Unknown:
                error = "Cannot load a resource with an unknown type.";
                return false;
        }
        error = "Unsupported resource type.";
        return false;
    }

    ResourceHandle ResourceManager::LoadFileAndAcquire(
        ResourceType type,
        const std::string& key,
        const std::filesystem::path& absolutePath,
        std::string* error)
    {
        if (error)
            error->clear();

        const std::string cacheKey = TypePrefix(type) + key;
        if (const auto existing = m_KeyToId.find(cacheKey); existing != m_KeyToId.end())
        {
            auto& entry = m_Entries.at(existing->second);
            ++entry.RefCount;
            return entry.Handle;
        }

        std::error_code fileError;
        if (!std::filesystem::is_regular_file(absolutePath, fileError) || fileError)
        {
            Fail(error, "Resource file does not exist: " + absolutePath.string());
            return {};
        }

        std::shared_ptr<void> data;
        std::string payloadError;
        if (!LoadPayload(type, absolutePath, data, payloadError))
        {
            Fail(error, payloadError);
            return {};
        }

        const std::uint64_t id = m_NextId++;
        Entry entry;
        entry.Handle = ResourceHandle{id, type};
        entry.Key = cacheKey;
        entry.Data = std::move(data);
        entry.RefCount = 1;
        m_KeyToId.emplace(cacheKey, id);
        const ResourceHandle handle = entry.Handle;
        m_Entries.emplace(id, std::move(entry));
        return handle;
    }

    ResourceHandle ResourceManager::LoadPathTyped(
        ResourceType type,
        const std::filesystem::path& path,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            Fail(error, "ResourceManager is not initialized.");
            return {};
        }
        if (path.empty())
        {
            Fail(error, "Cannot load a resource from an empty path.");
            return {};
        }

        std::filesystem::path absolute = path;
        if (absolute.is_relative() && !m_ProjectRoot.empty())
            absolute = m_ProjectRoot / absolute;
        std::error_code normalizeError;
        const auto canonical = std::filesystem::weakly_canonical(absolute, normalizeError);
        if (!normalizeError)
            absolute = canonical;

        std::string key;
        if (m_Registry && m_Registry->IsInitialized() && !m_ProjectRoot.empty())
        {
            std::error_code relativeError;
            const auto relative = std::filesystem::relative(absolute, m_ProjectRoot, relativeError);
            if (!relativeError && !relative.empty())
            {
                if (const AssetRecord* record = m_Registry->FindByPath(relative))
                    key = "asset:" + record->Id.ToString();
            }
        }
        if (key.empty())
            key = "path:" + NormalizePathKey(absolute);

        return LoadFileAndAcquire(type, key, absolute, error);
    }

    ResourceHandle ResourceManager::LoadAssetTyped(
        ResourceType type,
        const AssetId& assetId,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!m_Initialized)
        {
            Fail(error, "ResourceManager is not initialized.");
            return {};
        }
        if (!assetId.IsValid())
        {
            Fail(error, "Cannot load a resource for an invalid AssetId.");
            return {};
        }
        if (!m_Registry)
        {
            if (error)
                *error = "No asset registry is available to resolve asset " + assetId.ToString() + ".";
            return {};
        }

        const std::string key = "asset:" + assetId.ToString();
        const std::string cacheKey = TypePrefix(type) + key;
        if (const auto existing = m_KeyToId.find(cacheKey); existing != m_KeyToId.end())
        {
            auto& entry = m_Entries.at(existing->second);
            ++entry.RefCount;
            return entry.Handle;
        }

        const AssetRecord* record = m_Registry->Find(assetId);
        if (!record)
        {
            Fail(error, "Asset " + assetId.ToString() + " is not registered in the active project.");
            return {};
        }
        AssetType expected = AssetType::Unknown;
        if (ExpectedAssetType(type, expected) && record->Type != expected)
        {
            Fail(error, "Asset '" + record->RelativePath.generic_string() + "' is a " +
                std::string(AssetTypeToString(record->Type)) + ", expected a " +
                std::string(AssetTypeToString(expected)) + ".");
            return {};
        }

        const std::filesystem::path absolute = m_ProjectRoot.empty()
            ? record->RelativePath
            : m_ProjectRoot / record->RelativePath;
        return LoadFileAndAcquire(type, key, absolute, error);
    }

    ResourceHandle ResourceManager::RegisterTyped(
        ResourceType type,
        std::string key,
        std::shared_ptr<void> resource)
    {
        if (!m_Initialized || type == ResourceType::Unknown || key.empty() || !resource)
            return {};
        const std::string cacheKey = TypePrefix(type) + "registered:" + key;
        if (const auto found = m_KeyToId.find(cacheKey); found != m_KeyToId.end())
        {
            auto& entry = m_Entries.at(found->second);
            ++entry.RefCount;
            return entry.Handle;
        }
        const ResourceHandle handle{m_NextId++, type};
        m_Entries.emplace(handle.Id, Entry{handle, cacheKey, std::move(resource), 1});
        m_KeyToId.emplace(cacheKey, handle.Id);
        return handle;
    }
}
