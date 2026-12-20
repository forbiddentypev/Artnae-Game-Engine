#pragma once

#include <Math/Math.h>

#include <string>
#include <vector>

namespace Artnae
{
    template<typename T>
    struct AnimationKey
    {
        float Time = 0.0f;
        T Value{};
    };

    struct BoneAnimationChannel
    {
        int Bone = -1;
        std::vector<AnimationKey<Math::Vector3>> Positions;
        std::vector<AnimationKey<Math::Quaternion>> Rotations;
        std::vector<AnimationKey<Math::Vector3>> Scales;
    };

    // A skeletal animation clip. Time is in seconds; tracks are sorted by key time.
    struct AnimationClip
    {
        std::string Name;
        float Duration = 0.0f;
        std::vector<BoneAnimationChannel> Channels;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return Duration >= 0.0f;
        }
    };
}
