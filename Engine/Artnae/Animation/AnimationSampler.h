#pragma once

#include "AnimationClip.h"
#include "Skeleton.h"

#include <Math/Math.h>

#include <vector>

namespace Artnae
{
    // Evaluated skeleton pose. Each array contains one entry per skeleton bone.
    struct SampledPose
    {
        std::vector<Math::Vector3> Positions;
        std::vector<Math::Quaternion> Rotations;
        std::vector<Math::Vector3> Scales;
        std::vector<Math::Matrix4> LocalMatrices;
        std::vector<Math::Matrix4> WorldMatrices;
        std::vector<Math::Matrix4> SkinMatrices;

        [[nodiscard]] bool IsCompatibleWith(const Skeleton& skeleton) const noexcept
        {
            return Positions.size() == static_cast<std::size_t>(skeleton.GetBoneCount()) &&
                Rotations.size() == Positions.size() && Scales.size() == Positions.size() &&
                LocalMatrices.size() == Positions.size() && WorldMatrices.size() == Positions.size() &&
                SkinMatrices.size() == Positions.size();
        }
    };

    class AnimationSampler
    {
    public:
        // Evaluates the clip at the requested time and fills the pose, including world and skin matrices.
        // When loop is true, time wraps within [0, Duration); otherwise it is clamped.
        static void Evaluate(
            const AnimationClip& clip,
            const Skeleton& skeleton,
            float time,
            bool loop,
            SampledPose& outPose);

        // Fills the pose with the skeleton bind pose.
        static void EvaluateBindPose(const Skeleton& skeleton, SampledPose& outPose);

        // Recomputes local, world, and skin matrices from the sampled TRS values.
        static void ComputeMatrices(const Skeleton& skeleton, SampledPose& pose);
    };
}
