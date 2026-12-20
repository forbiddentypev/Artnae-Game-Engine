#include "Skinning.h"

#include <cmath>
#include <stdexcept>

namespace Artnae
{
    void SkinPositions(
        const std::vector<Math::Vector3>& bindPositions,
        const std::vector<SkinInfluence>& influences,
        const Skeleton& skeleton,
        const SampledPose& pose,
        std::vector<Math::Vector3>& outPositions)
    {
        if (influences.size() != bindPositions.size())
            throw std::invalid_argument("Skinning influences must match the bind position count.");
        if (!pose.IsCompatibleWith(skeleton))
            throw std::invalid_argument("Skinning requires a pose evaluated for the given skeleton.");

        outPositions.resize(bindPositions.size());
        for (std::size_t vertex = 0; vertex < bindPositions.size(); ++vertex)
        {
            const Math::Vector3& position = bindPositions[vertex];
            const SkinInfluence& influence = influences[vertex];
            Math::Vector3 skinned{0.0f};
            float totalWeight = 0.0f;
            for (std::size_t slot = 0; slot < 4; ++slot)
            {
                const int bone = influence.Bones[slot];
                const float weight = influence.Weights[slot];
                if (!skeleton.IsValidBone(bone) || !(weight > 0.0f) || !std::isfinite(weight))
                    continue;
                const Math::Matrix4& skinMatrix = pose.SkinMatrices[static_cast<std::size_t>(bone)];
                skinned += Math::Vector3(skinMatrix * Math::Vector4(position, 1.0f)) * weight;
                totalWeight += weight;
            }
            outPositions[vertex] = totalWeight > 0.0f ? skinned / totalWeight : position;
        }
    }
}
