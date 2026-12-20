#include "AnimationSystem.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Artnae
{
    namespace
    {
        std::uint64_t EntityKey(Entity entity) noexcept
        {
            return (static_cast<std::uint64_t>(entity.GetIndex()) << 32) | entity.GetGeneration();
        }

        template<typename T>
        void SortAndValidateTrack(std::vector<AnimationKey<T>>& keys)
        {
            std::erase_if(keys, [](const AnimationKey<T>& key) {
                return !std::isfinite(key.Time) || key.Time < 0.0f;
            });
            std::stable_sort(keys.begin(), keys.end(), [](const AnimationKey<T>& left, const AnimationKey<T>& right) {
                return left.Time < right.Time;
            });
        }
    }

    void AnimationSystem::NormalizeClip(AnimationClip& clip)
    {
        if (clip.Duration < 0.0f || !std::isfinite(clip.Duration))
            clip.Duration = 0.0f;
        float maximumTime = clip.Duration;
        for (BoneAnimationChannel& channel : clip.Channels)
        {
            SortAndValidateTrack(channel.Positions);
            SortAndValidateTrack(channel.Rotations);
            SortAndValidateTrack(channel.Scales);
            for (const auto& key : channel.Positions)
                maximumTime = std::max(maximumTime, key.Time);
            for (const auto& key : channel.Rotations)
                maximumTime = std::max(maximumTime, key.Time);
            for (const auto& key : channel.Scales)
                maximumTime = std::max(maximumTime, key.Time);
        }
        clip.Duration = maximumTime;
    }

    void AnimationSystem::Update(Scene& scene, float deltaTime)
    {
        auto& registry = scene.GetRegistry();
        std::unordered_set<std::uint64_t> active;
        registry.Each<AnimatorComponent>([&](Entity entity, AnimatorComponent& animator) {
            const std::uint64_t key = EntityKey(entity);
            active.insert(key);

            const Skeleton* skeleton = animator.RuntimeSkeleton;
            if (!skeleton || !skeleton->IsValid() || skeleton->GetBoneCount() == 0)
            {
                m_Poses.erase(key);
                return;
            }

            const AnimationClip* clip = animator.RuntimeClip;
            if (animator.Playing && std::isfinite(deltaTime) && std::isfinite(animator.Speed))
            {
                animator.Time += deltaTime * animator.Speed;
                if (!clip || clip->Duration <= 0.0f)
                {
                    animator.Time = 0.0f;
                }
                else if (animator.Loop)
                {
                    animator.Time = std::fmod(animator.Time, clip->Duration);
                    if (animator.Time < 0.0f)
                        animator.Time += clip->Duration;
                }
                else
                {
                    animator.Time = std::clamp(animator.Time, 0.0f, clip->Duration);
                }
            }

            SampledPose& pose = m_Poses[key];
            if (clip && clip->IsValid())
                AnimationSampler::Evaluate(*clip, *skeleton, animator.Time, animator.Loop, pose);
            else
                AnimationSampler::EvaluateBindPose(*skeleton, pose);
        });

        for (auto iterator = m_Poses.begin(); iterator != m_Poses.end();)
        {
            if (active.find(iterator->first) == active.end())
                iterator = m_Poses.erase(iterator);
            else
                ++iterator;
        }
    }

    const SampledPose* AnimationSystem::GetPose(Entity entity) const noexcept
    {
        const auto iterator = m_Poses.find(EntityKey(entity));
        return iterator == m_Poses.end() ? nullptr : &iterator->second;
    }
}
