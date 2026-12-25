#pragma once

#include "Scene.h"

#include <string>

namespace Mofai
{
    // Returns the scene's primary camera entity, or an empty handle when none is marked Primary.
    [[nodiscard]] Entity FindPrimaryCamera(const Scene& scene);
    [[nodiscard]] bool HasPrimaryCamera(const Scene& scene);

    // Sets or clears Primary on a camera entity. Enabling Primary clears every other camera in the
    // scene first, so a scene can never contain conflicting primary cameras.
    [[nodiscard]] bool SetPrimaryCamera(Scene& scene, Entity camera, bool primary);

    // Clears Primary on all but the first primary camera (ordered by entity index). Returns the
    // number of conflicting cameras that were cleared and reports a warning when requested.
    [[nodiscard]] std::size_t EnforceSinglePrimaryCamera(Scene& scene, std::string* warning = nullptr);
}
