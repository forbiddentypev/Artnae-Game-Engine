#include "Scene.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <system_error>
#include <unordered_map>

namespace Artnae
{
    namespace
    {
        constexpr std::string_view SceneSignature = "ARTNAE_SCENE";
        constexpr std::uint32_t SceneFormatVersion = 1;
        constexpr std::size_t NoParent = std::numeric_limits<std::size_t>::max();

        struct EntityRecord
        {
            std::size_t Parent = NoParent;
            Transform LocalTransform;
        };

        std::uint64_t EntityKey(Entity entity) noexcept
        {
            return (static_cast<std::uint64_t>(entity.GetIndex()) << 32) | entity.GetGeneration();
        }

        bool IsFinite(const Transform& transform) noexcept
        {
            return std::isfinite(transform.Position.x) && std::isfinite(transform.Position.y) &&
                std::isfinite(transform.Position.z) && std::isfinite(transform.Rotation.x) &&
                std::isfinite(transform.Rotation.y) && std::isfinite(transform.Rotation.z) &&
                std::isfinite(transform.Rotation.w) && std::isfinite(transform.Scale.x) &&
                std::isfinite(transform.Scale.y) && std::isfinite(transform.Scale.z);
        }

        bool ValidateHierarchy(const std::vector<EntityRecord>& records)
        {
            std::vector<std::uint8_t> state(records.size(), 0);
            std::vector<std::size_t> path;
            for (std::size_t start = 0; start < records.size(); ++start)
            {
                if (state[start] == 2)
                    continue;
                path.clear();
                std::size_t current = start;
                while (current != NoParent && state[current] == 0)
                {
                    state[current] = 1;
                    path.push_back(current);
                    current = records[current].Parent;
                }
                if (current != NoParent && state[current] == 1)
                    return false;
                for (const std::size_t visited : path)
                    state[visited] = 2;
            }
            return true;
        }
    }

    bool Scene::SaveToFile(const std::filesystem::path& file, std::string* error) const
    {
        std::vector<Entity> entities;
        m_Registry.Each<Hierarchy>([&entities](Entity entity, const Hierarchy&) {
            entities.push_back(entity);
        });
        std::sort(entities.begin(), entities.end(), [](Entity left, Entity right) {
            return left.GetIndex() < right.GetIndex();
        });

        std::unordered_map<std::uint64_t, std::size_t> recordIds;
        recordIds.reserve(entities.size());
        for (std::size_t index = 0; index < entities.size(); ++index)
            recordIds.emplace(EntityKey(entities[index]), index);

        for (const Entity entity : entities)
        {
            if (!m_Registry.Has<Transform>(entity) || !IsFinite(m_Registry.Get<Transform>(entity)))
            {
                if (error)
                    *error = "Cannot save a scene with a missing or non-finite Transform component.";
                return false;
            }
        }

        std::ofstream output(file);
        if (!output)
        {
            if (error)
                *error = "Could not open scene file for writing: " + file.string();
            return false;
        }
        output.imbue(std::locale::classic());

        output << SceneSignature << ' ' << SceneFormatVersion << '\n';
        output << "entities " << entities.size() << '\n';
        output << std::setprecision(std::numeric_limits<float>::max_digits10);
        for (std::size_t index = 0; index < entities.size(); ++index)
        {
            const Entity entity = entities[index];
            const Entity parent = GetParent(entity);
            const auto parentRecord = recordIds.find(EntityKey(parent));
            const std::int64_t parentIndex = parent && parentRecord != recordIds.end()
                ? static_cast<std::int64_t>(parentRecord->second)
                : -1;
            const Transform& transform = m_Registry.Get<Transform>(entity);
            output << "entity " << index << ' ' << parentIndex << ' '
                << transform.Position.x << ' ' << transform.Position.y << ' ' << transform.Position.z << ' '
                << transform.Rotation.x << ' ' << transform.Rotation.y << ' '
                << transform.Rotation.z << ' ' << transform.Rotation.w << ' '
                << transform.Scale.x << ' ' << transform.Scale.y << ' ' << transform.Scale.z << '\n';
        }
        if (!output)
        {
            if (error)
                *error = "Failed while writing scene file: " + file.string();
            return false;
        }
        if (error)
            error->clear();
        return true;
    }

    bool Scene::LoadFromFile(const std::filesystem::path& file, std::string* error)
    {
        const auto setError = [error](const std::string& message) {
            if (error)
                *error = message;
        };

        std::ifstream input(file);
        if (!input)
        {
            setError("Could not open scene file for reading: " + file.string());
            return false;
        }
        input.imbue(std::locale::classic());

        std::string signature;
        std::uint32_t version = 0;
        std::string entitiesLabel;
        std::size_t entityCount = 0;
        if (!(input >> signature >> version >> entitiesLabel >> entityCount) ||
            signature != SceneSignature || version != SceneFormatVersion || entitiesLabel != "entities")
        {
            setError("Scene file has an invalid header or unsupported version.");
            return false;
        }

        std::vector<EntityRecord> records;
        if (entityCount > records.max_size() ||
            entityCount > static_cast<std::size_t>(std::numeric_limits<std::uint32_t>::max()))
        {
            setError("Scene entity count exceeds the supported limit.");
            return false;
        }
        std::error_code fileSizeError;
        const std::uintmax_t fileSize = std::filesystem::file_size(file, fileSizeError);
        if (!fileSizeError && entityCount > fileSize / 10)
        {
            setError("Scene entity count is larger than the file can contain.");
            return false;
        }
        records.resize(entityCount);

        for (std::size_t index = 0; index < entityCount; ++index)
        {
            std::string label;
            std::size_t recordId = 0;
            std::int64_t parentId = -1;
            Transform transform;
            if (!(input >> label >> recordId >> parentId
                >> transform.Position.x >> transform.Position.y >> transform.Position.z
                >> transform.Rotation.x >> transform.Rotation.y >> transform.Rotation.z >> transform.Rotation.w
                >> transform.Scale.x >> transform.Scale.y >> transform.Scale.z) ||
                label != "entity" || recordId != index || parentId < -1 ||
                (parentId >= 0 && static_cast<std::uint64_t>(parentId) >= entityCount) ||
                (parentId >= 0 && static_cast<std::size_t>(parentId) == index) || !IsFinite(transform))
            {
                setError("Scene file contains an invalid entity record at index " + std::to_string(index) + ".");
                return false;
            }
            records[index].Parent = parentId < 0 ? NoParent : static_cast<std::size_t>(parentId);
            records[index].LocalTransform = transform;
        }

        std::string trailing;
        if (input >> trailing)
        {
            setError("Scene file contains unexpected data after its entity records.");
            return false;
        }
        if (!input.eof())
        {
            setError("Scene file could not be parsed completely.");
            return false;
        }
        if (!ValidateHierarchy(records))
        {
            setError("Scene file contains a parent cycle.");
            return false;
        }

        Clear();
        std::vector<Entity> entities;
        entities.reserve(records.size());
        try
        {
            for (const EntityRecord& record : records)
            {
                const Entity entity = CreateEntity();
                m_Registry.Get<Transform>(entity) = record.LocalTransform;
                entities.push_back(entity);
            }
            for (std::size_t index = 0; index < records.size(); ++index)
            {
                if (records[index].Parent != NoParent && !SetParent(entities[index], entities[records[index].Parent]))
                    throw std::logic_error("Validated scene hierarchy could not be restored.");
            }
        }
        catch (const std::exception& exception)
        {
            Clear();
            setError(std::string("Could not load scene data: ") + exception.what());
            return false;
        }

        if (error)
            error->clear();
        return true;
    }
}
