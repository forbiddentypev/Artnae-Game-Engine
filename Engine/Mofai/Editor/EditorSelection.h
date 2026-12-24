#pragma once

#include <ECS/ECS.h>
#include <Scene/Scene.h>

#include <string>
#include <string_view>

namespace Mofai::Editor
{
    // Human-readable label shared by the Hierarchy and Properties: the entity's NameComponent
    // when set, otherwise a stable fallback derived from its registry index.
    [[nodiscard]] inline std::string GetEntityDisplayName(const Scene& scene, Entity entity)
    {
        const std::string_view name = scene.GetName(entity);
        if (!name.empty())
            return std::string{name};
        if (!entity)
            return "None";
        return "Entity " + std::to_string(entity.GetIndex());
    }

    // Compact "index:generation" identifier shown as secondary information.
    [[nodiscard]] inline std::string GetEntityHandleLabel(Entity entity)
    {
        return std::to_string(entity.GetIndex()) + ":" + std::to_string(entity.GetGeneration());
    }

    // True when 'ancestor' is 'entity' itself or one of its parents in the scene hierarchy.
    [[nodiscard]] inline bool IsEntityOrAncestor(const Scene& scene, Entity ancestor, Entity entity)
    {
        for (Entity current = entity; current; current = scene.GetParent(current))
        {
            if (current == ancestor)
                return true;
        }
        return false;
    }
}
