#pragma once

#include <Math/Math.h>

#include <glm/gtc/matrix_transform.hpp>

namespace Mofai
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

    // Decomposes an affine matrix into translation, rotation, and scale for scene nodes.
    [[nodiscard]] inline Transform TransformFromMatrix(const Math::Matrix4& matrix)
    {
        Transform transform;
        transform.Position = {matrix[3][0], matrix[3][1], matrix[3][2]};
        Math::Vector3 columns[3] = {
            {matrix[0][0], matrix[0][1], matrix[0][2]},
            {matrix[1][0], matrix[1][1], matrix[1][2]},
            {matrix[2][0], matrix[2][1], matrix[2][2]}
        };
        float scales[3] = {
            glm::length(columns[0]),
            glm::length(columns[1]),
            glm::length(columns[2])
        };
        Math::Matrix3 rotationBasis{1.0f};
        for (int axis = 0; axis < 3; ++axis)
        {
            if (scales[axis] > 1e-8f)
                rotationBasis[axis] = columns[axis] / scales[axis];
            else
                scales[axis] = 1.0f;
        }
        if (glm::determinant(Math::Matrix3{
                {matrix[0][0], matrix[0][1], matrix[0][2]},
                {matrix[1][0], matrix[1][1], matrix[1][2]},
                {matrix[2][0], matrix[2][1], matrix[2][2]}}) < 0.0f)
        {
            scales[0] = -scales[0];
            rotationBasis[0] = -rotationBasis[0];
        }
        const Math::Quaternion rotation = glm::quat_cast(rotationBasis);
        if (glm::dot(rotation, rotation) > 0.0f)
            transform.Rotation = glm::normalize(rotation);
        transform.Scale = {scales[0], scales[1], scales[2]};
        return transform;
    }
}
