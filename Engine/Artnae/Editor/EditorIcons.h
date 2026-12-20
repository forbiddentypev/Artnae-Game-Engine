#pragma once

#include <cstddef>
#include <string_view>

namespace Artnae::Editor
{
    enum class EditorIcon : std::size_t
    {
        Audio,
        CodeFolder,
        Folder,
        Material,
        Mesh,
        OpenFolder,
        Script,
        Shader,
        Texture,
        Count
    };

    inline constexpr std::size_t EditorIconCount = static_cast<std::size_t>(EditorIcon::Count);

    [[nodiscard]] std::string_view GetEditorIconName(EditorIcon icon) noexcept;
    // Returns the original SVG artwork embedded from Engine/Artnae/Editor/Icons at build time.
    [[nodiscard]] std::string_view GetEditorIconSvg(EditorIcon icon) noexcept;
}
