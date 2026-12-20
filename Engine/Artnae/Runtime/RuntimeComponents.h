#pragma once

#include <Assets/Assets.h>
#include <cstdint>

namespace Artnae
{
    // Register runtime component formats before loading or saving scenes outside a running game.
    void RegisterRuntimeComponents();

    // Persistent asset references. The runtime resolves these into transient renderer handles.
    struct RenderableComponent
    {
        AssetId Model;
        AssetId Material;
        std::uint32_t MeshIndex = 0;
        bool Skinned = false;
        bool Visible = true;
        bool CastShadows = true;
        friend bool operator==(const RenderableComponent&, const RenderableComponent&) = default;
    };
}
