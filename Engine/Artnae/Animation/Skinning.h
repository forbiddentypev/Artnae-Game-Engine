#pragma once

#include "AnimationSampler.h"
#include "Skeleton.h"

#include <Math/Math.h>

#include <array>
#include <vector>

namespace Artnae
{
    struct SkinInfluence
    {
        std::array<int, 4> Bones{-1, -1, -1, -1};
        std::array<float, 4> Weights{0.0f, 0.0f, 0.0f, 0.0f};
    };

    // CPU linear-blend skinning of bind-pose positions using evaluated bone matrices.
    void SkinPositions(
        const std::vector<Math::Vector3>& bindPositions,
        const std::vector<SkinInfluence>& influences,
        const Skeleton& skeleton,
        const SampledPose& pose,
        std::vector<Math::Vector3>& outPositions);
}
