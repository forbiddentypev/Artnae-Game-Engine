#include "InspectorPanel.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace Artnae::Editor
{
    void InspectorPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ActiveScene || !*context.Selection ||
            !context.ActiveScene->GetRegistry().IsAlive(*context.Selection))
        {
            ImGui::TextUnformatted("Select an entity to inspect it.");
            ImGui::End();
            return;
        }

        const Entity entity = *context.Selection;
        auto& registry = context.ActiveScene->GetRegistry();
        if (!registry.Has<Transform>(entity))
        {
            ImGui::TextUnformatted("Selected entity has no Transform component.");
            ImGui::End();
            return;
        }

        ImGui::Text("Entity %u (generation %u)", entity.GetIndex(), entity.GetGeneration());
        ImGui::Separator();
        Transform& transform = registry.Get<Transform>(entity);
        ImGui::DragFloat3("Position", &transform.Position.x, 0.05f);
        ImGui::DragFloat3("Scale", &transform.Scale.x, 0.05f);
        float rotation[4] = {transform.Rotation.x, transform.Rotation.y,
            transform.Rotation.z, transform.Rotation.w};
        if (ImGui::DragFloat4("Rotation (x y z w)", rotation, 0.01f))
        {
            Math::Quaternion edited{rotation[3], rotation[0], rotation[1], rotation[2]};
            const float length = glm::length(edited);
            if (length > 1e-6f)
                transform.Rotation = glm::normalize(edited);
        }

        ImGui::Separator();
        const Entity parent = context.ActiveScene->GetParent(entity);
        const std::string parentLabel = parent
            ? "Entity " + std::to_string(parent.GetIndex())
            : "None";
        if (ImGui::BeginCombo("Parent", parentLabel.c_str()))
        {
            if (ImGui::Selectable("None", !parent))
                (void)context.ActiveScene->Detach(entity);
            for (const Entity candidate : context.ActiveScene->GetEntities())
            {
                if (candidate == entity)
                    continue;
                const std::string label = "Entity " + std::to_string(candidate.GetIndex());
                if (ImGui::Selectable(label.c_str(), candidate == parent))
                    (void)context.ActiveScene->SetParent(entity, candidate);
            }
            ImGui::EndCombo();
        }

        const Math::Vector3 worldPosition = Math::Vector3(context.ActiveScene->GetWorldTransform(entity)[3]);
        ImGui::Text("World position: %.2f, %.2f, %.2f", worldPosition.x, worldPosition.y, worldPosition.z);
        ImGui::End();
    }
}
