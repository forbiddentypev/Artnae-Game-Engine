#include "AssetIconCache.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define NANOSVG_IMPLEMENTATION
#include <nanosvg.h>
#define NANOSVGRAST_IMPLEMENTATION
#include <nanosvgrast.h>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <utility>

namespace Artnae::Editor
{
    namespace
    {
        constexpr int IconRasterSize = 96;
        constexpr std::size_t MaxCachedThumbnails = 64;

        struct NsvgImageDeleter
        {
            void operator()(NSVGimage* image) const noexcept { nsvgDelete(image); }
        };

        struct NsvgRasterizerDeleter
        {
            void operator()(NSVGrasterizer* rasterizer) const noexcept { nsvgDeleteRasterizer(rasterizer); }
        };
    }

    bool RasterizeEditorIcon(
        std::string_view svg,
        int size,
        RasterizedIcon& icon,
        std::string* error)
    {
        icon = {};
        if (error)
            error->clear();
        if (svg.empty())
        {
            if (error)
                *error = "Editor icon artwork is empty.";
            return false;
        }
        if (size <= 0 || size > 2048)
        {
            if (error)
                *error = "Editor icon raster size is out of range.";
            return false;
        }

        std::vector<char> source(svg.begin(), svg.end());
        source.push_back('\0');
        std::unique_ptr<NSVGimage, NsvgImageDeleter> image(nsvgParse(source.data(), "px", 96.0f));
        if (!image || image->width <= 0.0f || image->height <= 0.0f || !image->shapes)
        {
            if (error)
                *error = "Editor icon artwork could not be parsed as SVG.";
            return false;
        }

        // The supplied icons use theme-neutral fills, outlines, or currentColor.
        // Normalize every painted shape to opaque white so the UI can tint it with the active palette.
        for (NSVGshape* shape = image->shapes; shape != nullptr; shape = shape->next)
        {
            if (shape->fill.type != NSVG_PAINT_NONE)
            {
                shape->fill.type = NSVG_PAINT_COLOR;
                shape->fill.color = 0xFFFFFFFFu;
            }
            if (shape->stroke.type != NSVG_PAINT_NONE)
            {
                shape->stroke.type = NSVG_PAINT_COLOR;
                shape->stroke.color = 0xFFFFFFFFu;
            }
        }

        std::unique_ptr<NSVGrasterizer, NsvgRasterizerDeleter> rasterizer(nsvgCreateRasterizer());
        if (!rasterizer)
        {
            if (error)
                *error = "Editor icon rasterizer could not be created.";
            return false;
        }

        const std::size_t pixelCount = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
        if (pixelCount > std::numeric_limits<std::size_t>::max() / 4)
        {
            if (error)
                *error = "Editor icon raster size overflows the pixel buffer.";
            return false;
        }
        icon.Width = size;
        icon.Height = size;
        icon.Rgba.assign(pixelCount * 4, 0);

        const float scale = static_cast<float>(size) / std::max(image->width, image->height);
        const float offsetX = (static_cast<float>(size) - image->width * scale) * 0.5f;
        const float offsetY = (static_cast<float>(size) - image->height * scale) * 0.5f;
        nsvgRasterize(
            rasterizer.get(),
            image.get(),
            offsetX,
            offsetY,
            scale,
            icon.Rgba.data(),
            size,
            size,
            size * 4);
        return true;
    }

    AssetIconCache::~AssetIconCache() = default;

    void AssetIconCache::Retire(TextureHandle handle)
    {
        if (handle)
            m_Retired.push_back(handle);
    }

    void AssetIconCache::DestroyHandles(Renderer& renderer, std::vector<TextureHandle>& handles) noexcept
    {
        if (renderer.IsReady())
        {
            std::string error;
            for (TextureHandle handle : handles)
            {
                if (handle)
                    (void)renderer.DestroyTexture(handle, &error);
            }
        }
        handles.clear();
    }

    void AssetIconCache::ResetState() noexcept
    {
        m_Icons = {};
        m_Thumbnails.clear();
        m_Retired.clear();
        m_UseCounter = 0;
    }

    void AssetIconCache::BeginFrame() noexcept
    {
        if (m_Renderer && m_Renderer->IsReady() && !m_Retired.empty())
            DestroyHandles(*m_Renderer, m_Retired);
        else if (m_Renderer && !m_Renderer->IsReady())
            m_Retired.clear();
    }

    bool AssetIconCache::GetIconView(Renderer& renderer, EditorIcon icon, TextureView& view)
    {
        view = {};
        if (!renderer.IsReady())
            return false;
        const auto index = static_cast<std::size_t>(icon);
        if (index >= EditorIconCount)
            return false;

        if (m_Renderer != &renderer)
        {
            if (m_Renderer)
                Release(*m_Renderer);
            else
                ResetState();
            m_Renderer = &renderer;
        }

        IconSlot& slot = m_Icons[index];
        if (!slot.Attempted)
        {
            slot.Attempted = true;
            RasterizedIcon rasterized;
            std::string error;
            if (RasterizeEditorIcon(GetEditorIconSvg(icon), IconRasterSize, rasterized, &error))
            {
                TextureHandle handle;
                if (renderer.CreateTexture(
                        rasterized.Width,
                        rasterized.Height,
                        rasterized.Rgba,
                        handle,
                        &error))
                {
                    TextureView textureView;
                    if (renderer.GetTextureView(handle, textureView))
                    {
                        slot.Handle = handle;
                        slot.View = textureView;
                    }
                    else
                    {
                        (void)renderer.DestroyTexture(handle, &error);
                    }
                }
            }
        }

        if (!slot.View)
            return false;
        view = slot.View;
        return true;
    }

    void AssetIconCache::EvictOldestThumbnail()
    {
        if (m_Thumbnails.empty())
            return;
        auto oldest = m_Thumbnails.begin();
        for (auto iterator = m_Thumbnails.begin(); iterator != m_Thumbnails.end(); ++iterator)
        {
            if (iterator->second.LastUsed < oldest->second.LastUsed)
                oldest = iterator;
        }
        if (!oldest->second.Failed)
            Retire(oldest->second.Handle);
        m_Thumbnails.erase(oldest);
    }

    bool AssetIconCache::GetThumbnailView(
        Renderer& renderer,
        const std::filesystem::path& assetRoot,
        const AssetRecord& record,
        TextureView& view)
    {
        view = {};
        if (!renderer.IsReady() || record.Type != AssetType::Texture)
            return false;

        if (m_Renderer != &renderer)
        {
            if (m_Renderer)
                Release(*m_Renderer);
            else
                ResetState();
            m_Renderer = &renderer;
        }

        const std::uint64_t useOrder = ++m_UseCounter;
        auto existing = m_Thumbnails.find(record.Id);
        if (existing != m_Thumbnails.end())
        {
            existing->second.LastUsed = useOrder;
            if (existing->second.Failed)
                return false;
            view = existing->second.View;
            return static_cast<bool>(view);
        }

        while (m_Thumbnails.size() >= MaxCachedThumbnails)
            EvictOldestThumbnail();

        ThumbnailEntry entry;
        TextureHandle handle;
        std::string error;
        if (renderer.CreateTextureFromFile(assetRoot / record.RelativePath, handle, &error))
        {
            TextureView textureView;
            if (renderer.GetTextureView(handle, textureView))
            {
                entry.Handle = handle;
                entry.View = textureView;
            }
            else
            {
                (void)renderer.DestroyTexture(handle, &error);
                entry.Failed = true;
            }
        }
        else
        {
            entry.Failed = true;
        }
        entry.LastUsed = useOrder;
        view = entry.View;
        m_Thumbnails.emplace(record.Id, entry);
        return static_cast<bool>(view);
    }

    void AssetIconCache::ClearThumbnails() noexcept
    {
        for (const auto& [id, entry] : m_Thumbnails)
        {
            (void)id;
            if (!entry.Failed)
                Retire(entry.Handle);
        }
        m_Thumbnails.clear();
    }

    void AssetIconCache::Release(Renderer& renderer) noexcept
    {
        if (m_Renderer == &renderer)
        {
            std::vector<TextureHandle> handles = std::move(m_Retired);
            handles.reserve(handles.size() + EditorIconCount + m_Thumbnails.size());
            for (const IconSlot& slot : m_Icons)
            {
                if (slot.Handle)
                    handles.push_back(slot.Handle);
            }
            for (const auto& [id, entry] : m_Thumbnails)
            {
                (void)id;
                if (!entry.Failed && entry.Handle)
                    handles.push_back(entry.Handle);
            }
            DestroyHandles(renderer, handles);
        }
        ResetState();
        m_Renderer = nullptr;
    }

    void AssetIconCache::Release() noexcept
    {
        ResetState();
        m_Renderer = nullptr;
    }
}
