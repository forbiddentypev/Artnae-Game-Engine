#pragma once

#include <Math/Math.h>
#include <Scene/Transform.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <stdexcept>

namespace Artnae
{
    enum class ProjectionType
    {
        Perspective,
        Orthographic
    };

    class Camera
    {
    public:
        Camera()
        {
            RecalculateProjection();
        }

        [[nodiscard]] ProjectionType GetProjectionType() const noexcept { return m_ProjectionType; }
        [[nodiscard]] const Math::Matrix4& GetProjectionMatrix() const noexcept { return m_Projection; }
        [[nodiscard]] float GetVerticalFovDegrees() const noexcept { return m_VerticalFovDegrees; }
        [[nodiscard]] float GetOrthographicHeight() const noexcept { return m_OrthographicHeight; }
        [[nodiscard]] float GetAspectRatio() const noexcept { return m_AspectRatio; }
        [[nodiscard]] float GetNearPlane() const noexcept { return m_NearPlane; }
        [[nodiscard]] float GetFarPlane() const noexcept { return m_FarPlane; }

        void SetPerspective(float verticalFovDegrees, float aspectRatio, float nearPlane, float farPlane)
        {
            ValidateClipPlanes(nearPlane, farPlane);
            if (!std::isfinite(verticalFovDegrees) || verticalFovDegrees <= 0.0f || verticalFovDegrees >= 180.0f)
                throw std::invalid_argument("Perspective field of view must be between 0 and 180 degrees.");
            ValidateAspectRatio(aspectRatio);

            m_ProjectionType = ProjectionType::Perspective;
            m_VerticalFovDegrees = verticalFovDegrees;
            m_AspectRatio = aspectRatio;
            m_NearPlane = nearPlane;
            m_FarPlane = farPlane;
            RecalculateProjection();
        }

        void SetOrthographic(float viewHeight, float aspectRatio, float nearPlane, float farPlane)
        {
            ValidateClipPlanes(nearPlane, farPlane);
            if (!std::isfinite(viewHeight) || viewHeight <= 0.0f)
                throw std::invalid_argument("Orthographic view height must be greater than zero.");
            ValidateAspectRatio(aspectRatio);

            m_ProjectionType = ProjectionType::Orthographic;
            m_OrthographicHeight = viewHeight;
            m_AspectRatio = aspectRatio;
            m_NearPlane = nearPlane;
            m_FarPlane = farPlane;
            RecalculateProjection();
        }

        void SetAspectRatio(float aspectRatio)
        {
            ValidateAspectRatio(aspectRatio);
            m_AspectRatio = aspectRatio;
            RecalculateProjection();
        }

        [[nodiscard]] Math::Matrix4 GetViewMatrix(const Transform& transform) const
        {
            const auto inverseRotation = glm::mat4_cast(glm::inverse(transform.Rotation));
            return inverseRotation * glm::translate(Math::Matrix4{1.0f}, -transform.Position);
        }

    private:
        static void ValidateAspectRatio(float aspectRatio)
        {
            if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f)
                throw std::invalid_argument("Camera aspect ratio must be greater than zero.");
        }

        static void ValidateClipPlanes(float nearPlane, float farPlane)
        {
            if (!std::isfinite(nearPlane) || !std::isfinite(farPlane) || nearPlane <= 0.0f || farPlane <= nearPlane)
                throw std::invalid_argument("Camera clip planes must satisfy 0 < near < far.");
        }

        void RecalculateProjection()
        {
            if (m_ProjectionType == ProjectionType::Perspective)
            {
                m_Projection = glm::perspective(
                    glm::radians(m_VerticalFovDegrees), m_AspectRatio, m_NearPlane, m_FarPlane);
                return;
            }

            const float halfHeight = m_OrthographicHeight * 0.5f;
            const float halfWidth = halfHeight * m_AspectRatio;
            m_Projection = glm::ortho(
                -halfWidth, halfWidth, -halfHeight, halfHeight, m_NearPlane, m_FarPlane);
        }

        ProjectionType m_ProjectionType = ProjectionType::Perspective;
        float m_VerticalFovDegrees = 45.0f;
        float m_OrthographicHeight = 10.0f;
        float m_AspectRatio = 16.0f / 9.0f;
        float m_NearPlane = 0.1f;
        float m_FarPlane = 1000.0f;
        Math::Matrix4 m_Projection{1.0f};
    };
}
