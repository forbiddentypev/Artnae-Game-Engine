#include "Skeleton.h"

#include <stdexcept>

namespace Artnae
{
    int Skeleton::AddBone(
        std::string name,
        int parent,
        Transform bindLocalTransform,
        const Math::Matrix4& inverseBindMatrix)
    {
        if (name.empty() || parent < -1 || parent >= static_cast<int>(m_Bones.size()))
            return -1;
        Bone bone;
        bone.Name = std::move(name);
        bone.Parent = parent;
        bone.BindLocalTransform = bindLocalTransform;
        bone.InverseBindMatrix = inverseBindMatrix;
        m_Bones.push_back(std::move(bone));
        return static_cast<int>(m_Bones.size()) - 1;
    }

    int Skeleton::FindBone(std::string_view name) const noexcept
    {
        for (std::size_t index = 0; index < m_Bones.size(); ++index)
        {
            if (m_Bones[index].Name == name)
                return static_cast<int>(index);
        }
        return -1;
    }

    const Bone& Skeleton::GetBone(int index) const
    {
        if (!IsValidBone(index))
            throw std::out_of_range("Skeleton bone index is out of range.");
        return m_Bones[static_cast<std::size_t>(index)];
    }

    bool Skeleton::IsValid() const noexcept
    {
        for (std::size_t index = 0; index < m_Bones.size(); ++index)
        {
            const int parent = m_Bones[index].Parent;
            if (parent < -1 || parent >= static_cast<int>(index))
            {
                // Parent must reference an earlier bone, which also guarantees an acyclic hierarchy.
                return false;
            }
        }
        return true;
    }

    std::vector<int> Skeleton::GetTopologicalOrder() const
    {
        std::vector<int> order;
        order.reserve(m_Bones.size());
        for (std::size_t index = 0; index < m_Bones.size(); ++index)
            order.push_back(static_cast<int>(index));
        return order;
    }
}
