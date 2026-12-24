#pragma once

#include "PhysicsWorld.h"

#include <vector>

namespace Mofai
{
    struct PhysicsDebugLine
    {
        Math::Vector3 Start{0.0f};
        Math::Vector3 End{0.0f};
    };

    // Builds world-space wireframe segments for a collider using the entity's world transform.
    // Returns an empty list for invalid settings or transforms.
    [[nodiscard]] std::vector<PhysicsDebugLine> BuildColliderDebugLines(
        const RigidBodyComponent& body, const Math::Matrix4& worldTransform);

    // Convenience helper that collects collider wireframes for every live rigid body in a scene.
    [[nodiscard]] std::vector<PhysicsDebugLine> BuildScenePhysicsDebugLines(const Scene& scene);
}
