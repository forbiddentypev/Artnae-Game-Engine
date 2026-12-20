#pragma once

#include <Scene/Transform.h>

#include <string>
#include <string_view>
#include <vector>

namespace Artnae
{
    struct Bone
    {
        std::string Name;
        int Parent = -1;
        Transform BindLocalTransform;
        Math::Matrix4 InverseBindMatrix{1.0f};
    };

    // Hierarchical skeleton with a bind-local transform and inverse bind matrix per bone.
    class Skeleton
    {
    public:
        // Returns the new bone index, or -1 when parent is invalid or the name is empty.
        int AddBone(
            std::string name,
            int parent,
            Transform bindLocalTransform = {},
            const Math::Matrix4& inverseBindMatrix = Math::Matrix4{1.0f});

        void Clear() noexcept { m_Bones.clear(); }

        [[nodiscard]] int FindBone(std::string_view name) const noexcept;
        [[nodiscard]] int GetBoneCount() const noexcept { return static_cast<int>(m_Bones.size()); }
        [[nodiscard]] bool IsValidBone(int index) const noexcept
        {
            return index >= 0 && index < static_cast<int>(m_Bones.size());
        }
        [[nodiscard]] const Bone& GetBone(int index) const;
        [[nodiscard]] const std::vector<Bone>& GetBones() const noexcept { return m_Bones; }
        [[nodiscard]] bool IsValid() const noexcept;

        // Returns bone indices ordered so that every parent precedes its children.
        [[nodiscard]] std::vector<int> GetTopologicalOrder() const;

    private:
        std::vector<Bone> m_Bones;
    };
}
