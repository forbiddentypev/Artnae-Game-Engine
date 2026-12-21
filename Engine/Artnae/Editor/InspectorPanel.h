#pragma once

#include "EditorPanel.h"

#include <ECS/ECS.h>
#include <Math/Math.h>

namespace Artnae::Editor
{
    class InspectorPanel final : public EditorPanel
    {
    public:
        InspectorPanel() : EditorPanel("Inspector") {}
        void Render(PanelContext& context) override;

    private:
        // Cached Euler angles let the rotation be edited in degrees while the Transform stores a quaternion.
        // The cache is resynchronized whenever the transform changes outside the Inspector (e.g. gizmo drags).
        void SyncRotationCache(Entity entity, const Math::Quaternion& rotation);

        Entity m_RotationEntity;
        Math::Vector3 m_RotationEulerDegrees{};
    };
}
