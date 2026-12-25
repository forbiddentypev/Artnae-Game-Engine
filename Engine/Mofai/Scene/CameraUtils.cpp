#include "CameraUtils.h"

#include "Components.h"

namespace Mofai
{
    Entity FindPrimaryCamera(const Scene& scene)
    {
        Entity primary;
        const auto& registry = scene.GetRegistry();
        for (const Entity entity : scene.GetEntities())
        {
            if (!registry.Has<CameraComponent>(entity))
                continue;
            if (registry.Get<CameraComponent>(entity).Primary)
            {
                primary = entity;
                break;
            }
        }
        return primary;
    }

    bool HasPrimaryCamera(const Scene& scene)
    {
        return static_cast<bool>(FindPrimaryCamera(scene));
    }

    bool SetPrimaryCamera(Scene& scene, Entity camera, bool primary)
    {
        auto& registry = scene.GetRegistry();
        if (!camera || !registry.IsAlive(camera) || !registry.Has<CameraComponent>(camera))
            return false;

        if (primary)
        {
            for (const Entity entity : scene.GetEntities())
            {
                if (!registry.Has<CameraComponent>(entity))
                    continue;
                auto& component = registry.Get<CameraComponent>(entity);
                component.Primary = entity == camera;
            }
            return true;
        }

        registry.Get<CameraComponent>(camera).Primary = false;
        return true;
    }

    std::size_t EnforceSinglePrimaryCamera(Scene& scene, std::string* warning)
    {
        if (warning)
            warning->clear();
        auto& registry = scene.GetRegistry();
        bool keptPrimary = false;
        std::size_t cleared = 0;
        for (const Entity entity : scene.GetEntities())
        {
            if (!registry.Has<CameraComponent>(entity))
                continue;
            auto& camera = registry.Get<CameraComponent>(entity);
            if (!camera.Primary)
                continue;
            if (!keptPrimary)
            {
                keptPrimary = true;
                continue;
            }
            camera.Primary = false;
            ++cleared;
        }
        if (cleared > 0 && warning)
        {
            *warning = "Scene contained " + std::to_string(cleared + 1) +
                " primary cameras; only the first primary camera was kept.";
        }
        return cleared;
    }
}
