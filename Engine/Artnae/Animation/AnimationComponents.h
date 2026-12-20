#pragma once

#include "AnimationClip.h"
#include "Skeleton.h"

#include <Assets/Assets.h>

#include <string>

namespace Artnae
{
    // Runtime skeletal animation playback component. Runtime binding pointers are resolved by the
    // engine runtime and are never serialized.
    struct AnimatorComponent
    {
        AssetId Model;
        std::string ClipName;
        float Time = 0.0f;
        float Speed = 1.0f;
        bool Loop = true;
        bool Playing = true;

        // Runtime-only bindings filled by the runtime from the loaded model resource.
        const Skeleton* RuntimeSkeleton = nullptr;
        const AnimationClip* RuntimeClip = nullptr;
    };
}
