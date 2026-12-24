#pragma once

#include "Entity.h"

#include <Core/Memory/Allocator.h>

#include <atomic>
#include <cstddef>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Mofai
{
    namespace Detail
    {
        inline std::size_t NextComponentTypeId() noexcept
        {
            static std::atomic<std::size_t> next{0};
            return next.fetch_add(1, std::memory_order_relaxed);
        }

        template<typename T>
        std::size_t ComponentTypeId() noexcept
        {
            static const std::size_t id = NextComponentTypeId();
            return id;
        }
    }

    class Registry
    {
        class IStorage
        {
        public:
            virtual ~IStorage() = default;
            virtual void Erase(Entity entity) noexcept = 0;
            virtual void Clear() noexcept = 0;
        };

        template<typename T>
        class ComponentStorage final : public IStorage
        {
        public:
            template<typename... TArgs>
            T& Emplace(Entity entity, TArgs&&... args)
            {
                static_assert(std::is_move_constructible_v<T>, "ECS components must be move constructible");
                if (Contains(entity))
                    throw std::logic_error("Entity already has this component.");

                const auto index = static_cast<std::size_t>(entity.GetIndex());
                if (index >= m_Sparse.size())
                    m_Sparse.resize(index + 1, InvalidIndex);

                m_Components.emplace_back(std::forward<TArgs>(args)...);
                try
                {
                    m_Entities.push_back(entity);
                }
                catch (...)
                {
                    m_Components.pop_back();
                    throw;
                }
                m_Sparse[index] = m_Entities.size() - 1;
                return m_Components.back();
            }

            [[nodiscard]] bool Contains(Entity entity) const noexcept
            {
                const auto index = static_cast<std::size_t>(entity.GetIndex());
                if (index >= m_Sparse.size())
                    return false;
                const auto packed = m_Sparse[index];
                return packed != InvalidIndex && packed < m_Entities.size() && m_Entities[packed] == entity;
            }

            T& Get(Entity entity)
            {
                if (!Contains(entity))
                    throw std::out_of_range("Entity does not have this component.");
                return m_Components[m_Sparse[entity.GetIndex()]];
            }

            const T& Get(Entity entity) const
            {
                if (!Contains(entity))
                    throw std::out_of_range("Entity does not have this component.");
                return m_Components[m_Sparse[entity.GetIndex()]];
            }

            bool Remove(Entity entity)
            {
                if (!Contains(entity))
                    return false;
                static_assert(std::is_nothrow_swappable_v<T>,
                    "ECS components must be nothrow swappable for removal and entity destruction");

                const auto index = static_cast<std::size_t>(entity.GetIndex());
                const auto packed = m_Sparse[index];
                const auto last = m_Entities.size() - 1;
                if (packed != last)
                {
                    std::swap(m_Entities[packed], m_Entities[last]);
                    std::swap(m_Components[packed], m_Components[last]);
                    m_Sparse[m_Entities[packed].GetIndex()] = packed;
                }
                m_Entities.pop_back();
                m_Components.pop_back();
                m_Sparse[index] = InvalidIndex;
                return true;
            }

            void Erase(Entity entity) noexcept override { (void)Remove(entity); }

            void Clear() noexcept override
            {
                m_Entities.clear();
                m_Components.clear();
                m_Sparse.clear();
            }

            template<typename TFunction>
            void Each(TFunction& function)
            {
                for (std::size_t i = 0; i < m_Entities.size(); ++i)
                    std::invoke(function, m_Entities[i], m_Components[i]);
            }

            template<typename TFunction>
            void Each(TFunction& function) const
            {
                for (std::size_t i = 0; i < m_Entities.size(); ++i)
                    std::invoke(function, m_Entities[i], std::as_const(m_Components[i]));
            }

        private:
            static constexpr std::size_t InvalidIndex = std::numeric_limits<std::size_t>::max();
            std::vector<Entity, Allocator<Entity>> m_Entities;
            std::vector<T, Allocator<T>> m_Components;
            std::vector<std::size_t, Allocator<std::size_t>> m_Sparse;
        };

    public:
        Registry() = default;
        Registry(const Registry&) = delete;
        Registry& operator=(const Registry&) = delete;

        [[nodiscard]] Entity Create()
        {
            if (!m_FreeIndices.empty())
            {
                const auto index = m_FreeIndices.back();
                m_FreeIndices.pop_back();
                return Entity(index, m_Generations[index]);
            }
            if (m_Generations.size() >= std::numeric_limits<std::uint32_t>::max())
                throw std::length_error("Registry entity capacity exceeded.");
            const auto index = static_cast<std::uint32_t>(m_Generations.size());
            m_Generations.push_back(0);
            return Entity(index, 0);
        }

        [[nodiscard]] bool IsAlive(Entity entity) const noexcept
        {
            return entity && entity.GetIndex() < m_Generations.size() &&
                m_Generations[entity.GetIndex()] == entity.GetGeneration();
        }

        bool Destroy(Entity entity)
        {
            if (!IsAlive(entity))
                return false;

            m_FreeIndices.reserve(m_FreeIndices.size() + 1);
            ++m_Generations[entity.GetIndex()];
            for (auto& entry : m_Storages)
                entry.second->Erase(entity);
            m_FreeIndices.push_back(entity.GetIndex());
            return true;
        }

        // Destroys every entity while invalidating all prior handles. New entities are
        // allocated from index 0 upward in deterministic order after the clear.
        void Clear() noexcept
        {
            for (auto& entry : m_Storages)
                entry.second->Clear();
            for (auto& generation : m_Generations)
                ++generation;
            m_FreeIndices.clear();
            m_FreeIndices.reserve(m_Generations.size());
            for (std::size_t index = m_Generations.size(); index > 0; --index)
                m_FreeIndices.push_back(static_cast<std::uint32_t>(index - 1));
        }

        template<typename T, typename... TArgs>
        T& Emplace(Entity entity, TArgs&&... args)
        {
            if (!IsAlive(entity))
                throw std::invalid_argument("Cannot add a component to an invalid entity.");
            return GetOrCreateStorage<T>().Emplace(entity, std::forward<TArgs>(args)...);
        }

        template<typename T>
        [[nodiscard]] bool Has(Entity entity) const noexcept
        {
            if (!IsAlive(entity))
                return false;
            const auto* storage = FindStorage<T>();
            return storage && storage->Contains(entity);
        }

        template<typename T>
        T& Get(Entity entity)
        {
            if (!IsAlive(entity))
                throw std::invalid_argument("Cannot get a component from an invalid entity.");
            auto* storage = FindStorage<T>();
            if (!storage)
                throw std::out_of_range("Component storage does not exist.");
            return storage->Get(entity);
        }

        template<typename T>
        const T& Get(Entity entity) const
        {
            if (!IsAlive(entity))
                throw std::invalid_argument("Cannot get a component from an invalid entity.");
            const auto* storage = FindStorage<T>();
            if (!storage)
                throw std::out_of_range("Component storage does not exist.");
            return storage->Get(entity);
        }

        template<typename T>
        bool Remove(Entity entity)
        {
            if (!IsAlive(entity))
                return false;
            auto* storage = FindStorage<T>();
            return storage && storage->Remove(entity);
        }

        // Do not add/remove queried components or destroy entities from within this iteration.
        template<typename TFirst, typename... TRest, typename TFunction>
        void Each(TFunction&& function)
        {
            auto* storage = FindStorage<TFirst>();
            if (!storage)
                return;

            auto matchingEntities = [this, &function](Entity entity, TFirst& firstComponent) {
                if ((Has<TRest>(entity) && ...))
                    std::invoke(function, entity, firstComponent, Get<TRest>(entity)...);
            };
            storage->Each(matchingEntities);
        }

        template<typename TFirst, typename... TRest, typename TFunction>
        void Each(TFunction&& function) const
        {
            const auto* storage = FindStorage<TFirst>();
            if (!storage)
                return;

            auto matchingEntities = [this, &function](Entity entity, const TFirst& firstComponent) {
                if ((Has<TRest>(entity) && ...))
                    std::invoke(function, entity, firstComponent, Get<TRest>(entity)...);
            };
            storage->Each(matchingEntities);
        }

    private:
        template<typename T>
        ComponentStorage<T>& GetOrCreateStorage()
        {
            const auto id = Detail::ComponentTypeId<T>();
            auto iterator = m_Storages.find(id);
            if (iterator == m_Storages.end())
            {
                auto storage = std::make_unique<ComponentStorage<T>>();
                iterator = m_Storages.emplace(id, std::move(storage)).first;
            }
            return static_cast<ComponentStorage<T>&>(*iterator->second);
        }

        template<typename T>
        ComponentStorage<T>* FindStorage() noexcept
        {
            const auto iterator = m_Storages.find(Detail::ComponentTypeId<T>());
            return iterator == m_Storages.end()
                ? nullptr
                : static_cast<ComponentStorage<T>*>(iterator->second.get());
        }

        template<typename T>
        const ComponentStorage<T>* FindStorage() const noexcept
        {
            const auto iterator = m_Storages.find(Detail::ComponentTypeId<T>());
            return iterator == m_Storages.end()
                ? nullptr
                : static_cast<const ComponentStorage<T>*>(iterator->second.get());
        }

        std::vector<std::uint32_t> m_Generations;
        std::vector<std::uint32_t> m_FreeIndices;
        std::unordered_map<std::size_t, std::unique_ptr<IStorage>> m_Storages;
    };
}
