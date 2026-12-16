#pragma once

#include <Math/Math.h>

#include <glm/gtc/matrix_transform.hpp>

namespace Artnae
{
    struct Transform
    {
        Math::Vector3 Position{0.0f};
        Math::Quaternion Rotation{1.0f, 0.0f, 0.0f, 0.0f};
        Math::Vector3 Scale{1.0f};

        [[nodiscard]] Math::Matrix4 GetMatrix() const
        {
            return glm::translate(Math::Matrix4{1.0f}, Position) *
                glm::mat4_cast(Rotation) *
                glm::scale(Math::Matrix4{1.0f}, Scale);
        }
    };
}
