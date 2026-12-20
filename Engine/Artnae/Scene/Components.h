#pragma once

#include <Math/Math.h>

#include <string>

namespace Artnae
{
    // Optional human-readable entity name used by the runtime and scene persistence.
    struct NameComponent
    {
        std::string Value;
    };

    // Runtime camera description. The runtime turns the primary camera entity into a View matrix.
    struct CameraComponent
    {
        bool Orthographic = false;
        bool Primary = true;
        float VerticalFovDegrees = 45.0f;
        float OrthographicHeight = 10.0f;
        float NearPlane = 0.1f;
        float FarPlane = 1000.0f;
    };
}
