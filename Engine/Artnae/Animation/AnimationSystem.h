#pragma once

#include "AnimationComponents.h"
#include "AnimationSampler.h"
#include "Skinning.h"

#include <Scene/Scene.h>

#include <cstdint>
#include <unordered_map>

namespace Artnae
{
    // Advances AnimatorComponent playback and stores evaluated poses per entity.
    class AnimationSystem
    {
    public:
        void Update(Scene& scene, float deltaTime);
        void Reset() noexcept { m_Poses.clear(); }

        // Returns the last evaluated pose for an entity, or null when none exists.
        [[nodiscard]] const SampledPose* GetPose(Entity entity) const noexcept;

        // Validates clip channel data against a skeleton and sorts track keys by time.
        static void NormalizeClip(AnimationClip& clip);

    private:
        std::unordered_map<std::uint64_t, SampledPose> m_Poses;
    };
}
