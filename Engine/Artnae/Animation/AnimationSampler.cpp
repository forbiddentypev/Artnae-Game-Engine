#include "AnimationSampler.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Artnae
{
    namespace
    {
        template<typename T, typename Interpolate>
        T SampleTrack(const std::vector<AnimationKey<T>>& keys, float time, Interpolate interpolate, const T& fallback)
        {
            if (keys.empty())
                return fallback;
            if (time <= keys.front().Time)
                return keys.front().Value;
            if (time >= keys.back().Time)
                return keys.back().Value;

            const auto next = std::upper_bound(keys.begin(), keys.end(), time,
                [](float value, const AnimationKey<T>& key) { return value < key.Time; });
            if (next == keys.begin())
                return keys.front().Value;
            const auto previous = std::prev(next);
            const float span = next->Time - previous->Time;
            if (!(span > 0.0f))
                return next->Value;
            const float blend = std::clamp((time - previous->Time) / span, 0.0f, 1.0f);
            return interpolate(previous->Value, next->Value, blend);
        }

        Math::Vector3 LerpVector(const Math::Vector3& a, const Math::Vector3& b, float t)
        {
            return a + (b - a) * t;
        }

        Math::Quaternion SlerpQuaternion(const Math::Quaternion& a, const Math::Quaternion& b, float t)
        {
            const Math::Quaternion normalizedA = glm::dot(a, a) > 0.0f ? glm::normalize(a) : Math::Quaternion{1.0f, 0.0f, 0.0f, 0.0f};
            const Math::Quaternion normalizedB = glm::dot(b, b) > 0.0f ? glm::normalize(b) : Math::Quaternion{1.0f, 0.0f, 0.0f, 0.0f};
            return glm::normalize(glm::slerp(normalizedA, normalizedB, t));
        }

        float NormalizeTime(float time, float duration, bool loop) noexcept
        {
            if (!(duration > 0.0f))
                return 0.0f;
            if (!std::isfinite(time))
                return 0.0f;
            if (!loop)
                return std::clamp(time, 0.0f, duration);
            float wrapped = std::fmod(time, duration);
            if (wrapped < 0.0f)
                wrapped += duration;
            return wrapped;
        }
    }

    void AnimationSampler::Evaluate(
        const AnimationClip& clip,
        const Skeleton& skeleton,
        float time,
        bool loop,
        SampledPose& outPose)
    {
        const std::size_t boneCount = static_cast<std::size_t>(skeleton.GetBoneCount());
        outPose.Positions.resize(boneCount);
        outPose.Rotations.resize(boneCount);
        outPose.Scales.resize(boneCount);
        outPose.LocalMatrices.resize(boneCount);
        outPose.WorldMatrices.resize(boneCount);
        outPose.SkinMatrices.resize(boneCount);

        for (std::size_t index = 0; index < boneCount; ++index)
        {
            const Transform& bind = skeleton.GetBone(static_cast<int>(index)).BindLocalTransform;
            outPose.Positions[index] = bind.Position;
            outPose.Rotations[index] = glm::dot(bind.Rotation, bind.Rotation) > 0.0f
                ? glm::normalize(bind.Rotation)
                : Math::Quaternion{1.0f, 0.0f, 0.0f, 0.0f};
            outPose.Scales[index] = bind.Scale;
        }

        const float sampleTime = NormalizeTime(time, clip.Duration, loop);
        for (const BoneAnimationChannel& channel : clip.Channels)
        {
            if (!skeleton.IsValidBone(channel.Bone))
                continue;
            const auto index = static_cast<std::size_t>(channel.Bone);
            outPose.Positions[index] = SampleTrack(channel.Positions, sampleTime, LerpVector, outPose.Positions[index]);
            outPose.Rotations[index] = SampleTrack(channel.Rotations, sampleTime, SlerpQuaternion, outPose.Rotations[index]);
            outPose.Scales[index] = SampleTrack(channel.Scales, sampleTime, LerpVector, outPose.Scales[index]);
        }

        ComputeMatrices(skeleton, outPose);
    }

    void AnimationSampler::EvaluateBindPose(const Skeleton& skeleton, SampledPose& outPose)
    {
        const std::size_t boneCount = static_cast<std::size_t>(skeleton.GetBoneCount());
        outPose.Positions.resize(boneCount);
        outPose.Rotations.resize(boneCount);
        outPose.Scales.resize(boneCount);
        outPose.LocalMatrices.resize(boneCount);
        outPose.WorldMatrices.resize(boneCount);
        outPose.SkinMatrices.resize(boneCount);

        for (std::size_t index = 0; index < boneCount; ++index)
        {
            const Transform& bind = skeleton.GetBone(static_cast<int>(index)).BindLocalTransform;
            outPose.Positions[index] = bind.Position;
            outPose.Rotations[index] = glm::dot(bind.Rotation, bind.Rotation) > 0.0f
                ? glm::normalize(bind.Rotation)
                : Math::Quaternion{1.0f, 0.0f, 0.0f, 0.0f};
            outPose.Scales[index] = bind.Scale;
        }
        ComputeMatrices(skeleton, outPose);
    }

    void AnimationSampler::ComputeMatrices(const Skeleton& skeleton, SampledPose& pose)
    {
        const std::size_t boneCount = static_cast<std::size_t>(skeleton.GetBoneCount());
        if (pose.Positions.size() != boneCount)
            throw std::invalid_argument("Sampled pose does not match the skeleton bone count.");
        pose.LocalMatrices.resize(boneCount);
        pose.WorldMatrices.resize(boneCount);
        pose.SkinMatrices.resize(boneCount);

        for (std::size_t index = 0; index < boneCount; ++index)
        {
            pose.LocalMatrices[index] =
                glm::translate(Math::Matrix4{1.0f}, pose.Positions[index]) *
                glm::mat4_cast(pose.Rotations[index]) *
                glm::scale(Math::Matrix4{1.0f}, pose.Scales[index]);
        }

        for (const int boneIndex : skeleton.GetTopologicalOrder())
        {
            const auto index = static_cast<std::size_t>(boneIndex);
            const int parent = skeleton.GetBone(boneIndex).Parent;
            if (parent < 0)
                pose.WorldMatrices[index] = pose.LocalMatrices[index];
            else
                pose.WorldMatrices[index] = pose.WorldMatrices[static_cast<std::size_t>(parent)] * pose.LocalMatrices[index];
            pose.SkinMatrices[index] = pose.WorldMatrices[index] * skeleton.GetBone(boneIndex).InverseBindMatrix;
        }
    }
}
