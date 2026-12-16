#pragma once

#include "Transform.h"

#include <ECS/ECS.h>

namespace Artnae
{
    class Scene
    {
    public:
        Scene() = default;
        Scene(const Scene&) = delete;
        Scene& operator=(const Scene&) = delete;

        [[nodiscard]] Entity CreateEntity()
        {
            const Entity entity = m_Registry.Create();
            m_Registry.Emplace<Transform>(entity);
            return entity;
        }

        bool DestroyEntity(Entity entity)
        {
            return m_Registry.Destroy(entity);
        }

        [[nodiscard]] Registry& GetRegistry() noexcept { return m_Registry; }
        [[nodiscard]] const Registry& GetRegistry() const noexcept { return m_Registry; }

    private:
        Registry m_Registry;
    };
}
