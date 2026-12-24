#pragma once

#include "EditorIcons.h"

#include <Assets/Asset.h>
#include <Renderer/Renderer.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Mofai::Editor
{
    struct RasterizedIcon
    {
        int Width = 0;
        int Height = 0;
        std::vector<std::uint8_t> Rgba;
    };

    // Rasterizes one of the editor's SVG icons to a white RGBA8 bitmap suitable for tinting in UI.
    [[nodiscard]] bool RasterizeEditorIcon(
        std::string_view svg,
        int size,
        RasterizedIcon& icon,
        std::string* error = nullptr);

    // Owns the GPU textures used by the Content Browser: category icons and real image thumbnails.
    // The cache borrows the Renderer; Release() must be called before the renderer/GL context is destroyed.
    class AssetIconCache
    {
    public:
        AssetIconCache() = default;
        ~AssetIconCache();
        AssetIconCache(const AssetIconCache&) = delete;
        AssetIconCache& operator=(const AssetIconCache&) = delete;

        // Retires textures evicted in the previous frame after that frame has finished rendering.
        void BeginFrame() noexcept;
        [[nodiscard]] bool GetIconView(Renderer& renderer, EditorIcon icon, TextureView& view);
        [[nodiscard]] bool GetThumbnailView(
            Renderer& renderer,
            const std::filesystem::path& assetRoot,
            const AssetRecord& record,
            TextureView& view);
        void ClearThumbnails() noexcept;
        void Release(Renderer& renderer) noexcept;
        void Release() noexcept;

        [[nodiscard]] Renderer* GetRenderer() const noexcept { return m_Renderer; }

    private:
        struct IconSlot
        {
            TextureHandle Handle;
            TextureView View;
            bool Attempted = false;
        };

        struct ThumbnailEntry
        {
            TextureHandle Handle;
            TextureView View;
            bool Failed = false;
            std::uint64_t LastUsed = 0;
        };

        void ResetState() noexcept;
        void DestroyHandles(Renderer& renderer, std::vector<TextureHandle>& handles) noexcept;
        void Retire(TextureHandle handle);
        void EvictOldestThumbnail();

        Renderer* m_Renderer = nullptr;
        std::array<IconSlot, EditorIconCount> m_Icons{};
        std::unordered_map<AssetId, ThumbnailEntry> m_Thumbnails;
        std::vector<TextureHandle> m_Retired;
        std::uint64_t m_UseCounter = 0;
    };
}
