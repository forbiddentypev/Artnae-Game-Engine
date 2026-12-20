#pragma once

#include "ResourceTypes.h"
#include "ModelLoader.h"
#include "WavLoader.h"

#include <Assets/Assets.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Artnae
{
    template<typename T>
    struct ResourceTypeOf;

    template<> struct ResourceTypeOf<MeshData> { static constexpr ResourceType Value = ResourceType::Mesh; };
    template<> struct ResourceTypeOf<TextureData> { static constexpr ResourceType Value = ResourceType::Texture; };
    template<> struct ResourceTypeOf<ShaderData> { static constexpr ResourceType Value = ResourceType::Shader; };
    template<> struct ResourceTypeOf<MaterialData> { static constexpr ResourceType Value = ResourceType::Material; };
    template<> struct ResourceTypeOf<AudioData> { static constexpr ResourceType Value = ResourceType::AudioClip; };
    template<> struct ResourceTypeOf<ModelData> { static constexpr ResourceType Value = ResourceType::Model; };

    // Runtime resource cache. Resources are keyed by AssetId when the asset registry knows the file
    // and by normalized path otherwise. Repeated loads share one payload and increment a refcount;
    // Release drops the payload and notifies unload listeners when the last reference is released.
    class ResourceManager
    {
    public:
        ResourceManager();
        ~ResourceManager();

        ResourceManager(const ResourceManager&) = delete;
        ResourceManager& operator=(const ResourceManager&) = delete;

        void Initialize(AssetRegistry* registry = nullptr, std::filesystem::path projectRoot = {});
        void Shutdown();
        void SetAssetRegistry(AssetRegistry* registry) noexcept { m_Registry = registry; }
        [[nodiscard]] AssetRegistry* GetAssetRegistry() const noexcept { return m_Registry; }
        [[nodiscard]] const std::filesystem::path& GetProjectRoot() const noexcept { return m_ProjectRoot; }
        [[nodiscard]] bool IsInitialized() const noexcept { return m_Initialized; }

        template<typename T>
        [[nodiscard]] ResourceHandle LoadAsset(const AssetId& assetId, std::string* error = nullptr)
        {
            return LoadAssetTyped(ResourceTypeOf<T>::Value, assetId, error);
        }

        template<typename T>
        [[nodiscard]] ResourceHandle LoadPath(const std::filesystem::path& path, std::string* error = nullptr)
        {
            return LoadPathTyped(ResourceTypeOf<T>::Value, path, error);
        }

        // Registers an already-built resource under a caller-chosen stable key (for procedural content).
        template<typename T>
        [[nodiscard]] ResourceHandle Register(std::string key, std::shared_ptr<T> resource)
        {
            return RegisterTyped(ResourceTypeOf<T>::Value, std::move(key), std::move(resource));
        }

        template<typename T>
        [[nodiscard]] const T* Get(ResourceHandle handle) const noexcept
        {
            if (handle.Type != ResourceTypeOf<T>::Value)
                return nullptr;
            const auto iterator = m_Entries.find(handle.Id);
            if (iterator == m_Entries.end() || iterator->second.Handle.Type != handle.Type)
                return nullptr;
            return static_cast<const T*>(iterator->second.Data.get());
        }

        template<typename T>
        [[nodiscard]] T* Get(ResourceHandle handle) noexcept
        {
            if (handle.Type != ResourceTypeOf<T>::Value)
                return nullptr;
            const auto iterator = m_Entries.find(handle.Id);
            if (iterator == m_Entries.end() || iterator->second.Handle.Type != handle.Type)
                return nullptr;
            return static_cast<T*>(iterator->second.Data.get());
        }

        template<typename T>
        [[nodiscard]] bool IsValid(ResourceHandle handle) const noexcept
        {
            return Get<T>(handle) != nullptr;
        }

        [[nodiscard]] bool IsLoaded(ResourceHandle handle) const noexcept;
        bool Release(ResourceHandle handle);
        void UnloadAll();
        [[nodiscard]] std::size_t GetLoadedCount() const noexcept { return m_Entries.size(); }
        [[nodiscard]] std::size_t GetLoadedCount(ResourceType type) const noexcept;

        // Adds a callback invoked for every unloaded resource (last reference released or UnloadAll).
        void AddUnloadListener(std::function<void(ResourceHandle)> listener);

        [[nodiscard]] const std::string& GetLastError() const noexcept { return m_LastError; }

        // Resolves an asset id through the active registry and project root.
        [[nodiscard]] bool ResolveAssetPath(
            const AssetId& assetId,
            std::filesystem::path& outPath,
            std::string* error = nullptr) const;

        // Loads a resource from any format-independent file path using an explicit resource type.
        [[nodiscard]] ResourceHandle LoadPathTyped(
            ResourceType type,
            const std::filesystem::path& path,
            std::string* error = nullptr);
        [[nodiscard]] ResourceHandle LoadAssetTyped(
            ResourceType type,
            const AssetId& assetId,
            std::string* error = nullptr);

    private:
        struct Entry
        {
            ResourceHandle Handle;
            std::string Key;
            std::shared_ptr<void> Data;
            std::uint32_t RefCount = 0;
        };

        [[nodiscard]] ResourceHandle LoadFileAndAcquire(
            ResourceType type,
            const std::string& key,
            const std::filesystem::path& absolutePath,
            std::string* error);
        [[nodiscard]] ResourceHandle RegisterTyped(
            ResourceType type,
            std::string key,
            std::shared_ptr<void> resource);
        [[nodiscard]] static std::string TypePrefix(ResourceType type);
        [[nodiscard]] static std::string NormalizePathKey(const std::filesystem::path& path);
        [[nodiscard]] bool LoadPayload(
            ResourceType type,
            const std::filesystem::path& absolutePath,
            std::shared_ptr<void>& outData,
            std::string& error);
        [[nodiscard]] static bool ExpectedAssetType(ResourceType type, AssetType& outType) noexcept;
        void Fail(std::string* error, const std::string& message);

        std::unordered_map<std::uint64_t, Entry> m_Entries;
        std::unordered_map<std::string, std::uint64_t> m_KeyToId;
        std::vector<std::function<void(ResourceHandle)>> m_UnloadListeners;
        AssetRegistry* m_Registry = nullptr;
        std::filesystem::path m_ProjectRoot;
        std::string m_LastError;
        std::uint64_t m_NextId = 1;
        bool m_Initialized = false;
    };
}
