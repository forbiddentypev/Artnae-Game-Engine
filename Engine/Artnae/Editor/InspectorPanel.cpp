#include "InspectorPanel.h"
#include "EditorDock.h"
#include "EditorSelection.h"
#include "ViewportController.h"

#include <Runtime/RuntimeComponents.h>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace Artnae::Editor
{
    namespace
    {
        void DrawResetContextItem(Math::Vector3& value, const Math::Vector3& reset)
        {
            if (ImGui::BeginPopupContextItem())
            {
                if (ImGui::MenuItem("Reset"))
                    value = reset;
                ImGui::EndPopup();
            }
        }

        void DrawRenderableInspector(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (!registry.Has<RenderableComponent>(entity))
                return;
            if (!ImGui::CollapsingHeader("Renderable", ImGuiTreeNodeFlags_DefaultOpen))
                return;

            RenderableComponent& renderable = registry.Get<RenderableComponent>(entity);
            const auto resolveAsset = [&context](const AssetId& id) -> std::string {
                if (!id.IsValid())
                    return "Unassigned";
                if (context.Assets && context.Assets->IsInitialized())
                {
                    if (const AssetRecord* record = context.Assets->Find(id))
                        return record->RelativePath.generic_string();
                }
                return id.ToString();
            };
            const std::string model = resolveAsset(renderable.Model);
            const std::string material = resolveAsset(renderable.Material);
            ImGui::TextDisabled("Model: %s", model.c_str());
            if (renderable.Model.IsValid())
                ImGui::SetItemTooltip("%s", renderable.Model.ToString().c_str());
            ImGui::TextDisabled("Material: %s", material.c_str());
            if (renderable.Material.IsValid())
                ImGui::SetItemTooltip("%s", renderable.Material.ToString().c_str());
            ImGui::DragScalar("Mesh index", ImGuiDataType_U32, &renderable.MeshIndex, 0.1f, nullptr, nullptr, "%u");
            ImGui::Checkbox("Visible", &renderable.Visible);
            ImGui::Checkbox("Cast shadows", &renderable.CastShadows);
            ImGui::BeginDisabled();
            bool skinned = renderable.Skinned;
            ImGui::Checkbox("Skinned", &skinned);
            ImGui::EndDisabled();
        }

        void DrawCameraInspector(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (!registry.Has<CameraComponent>(entity))
                return;
            if (!ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
                return;

            CameraComponent& camera = registry.Get<CameraComponent>(entity);
            ImGui::Checkbox("Orthographic", &camera.Orthographic);
            ImGui::Checkbox("Primary", &camera.Primary);
            ImGui::DragFloat("Vertical FOV", &camera.VerticalFovDegrees, 0.5f, 1.0f, 179.0f, "%.1f deg");
            ImGui::DragFloat("Ortho height", &camera.OrthographicHeight, 0.1f, 0.01f, 10000.0f, "%.2f");
            ImGui::DragFloat("Near plane", &camera.NearPlane, 0.01f, 0.001f, 1000.0f, "%.3f");
            ImGui::DragFloat("Far plane", &camera.FarPlane, 1.0f, 0.01f, 100000.0f, "%.2f");
        }
    }

    void InspectorPanel::SyncRotationCache(Entity entity, const Math::Quaternion& rotation)
    {
        if (m_RotationEntity == entity)
        {
            const Math::Quaternion cached = Math::Quaternion(glm::radians(m_RotationEulerDegrees));
            if (std::abs(glm::dot(cached, rotation)) >= 0.999999f)
                return;
        }
        m_RotationEntity = entity;
        const Math::Vector3 euler = glm::degrees(glm::eulerAngles(rotation));
        m_RotationEulerDegrees = {
            std::isfinite(euler.x) ? euler.x : 0.0f,
            std::isfinite(euler.y) ? euler.y : 0.0f,
            std::isfinite(euler.z) ? euler.z : 0.0f
        };
    }

    void InspectorPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ActiveScene || !context.Selection || !*context.Selection ||
            !context.ActiveScene->GetRegistry().IsAlive(*context.Selection))
        {
            ImGui::TextUnformatted("Select an entity to inspect it.");
            ImGui::End();
            return;
        }

        const Entity entity = *context.Selection;
        Scene& scene = *context.ActiveScene;
        auto& registry = scene.GetRegistry();

        char nameBuffer[128] = {};
        const std::string currentName(scene.GetName(entity));
        std::snprintf(nameBuffer, sizeof(nameBuffer), "%s", currentName.c_str());
        const std::string fallbackName = GetEntityDisplayName(scene, entity);
        if (ImGui::InputTextWithHint("Name", fallbackName.c_str(), nameBuffer, sizeof(nameBuffer)))
            scene.SetName(entity, nameBuffer);
        ImGui::TextDisabled("Entity %s", GetEntityHandleLabel(entity).c_str());

        if (!registry.Has<Transform>(entity))
        {
            ImGui::TextUnformatted("Selected entity has no Transform component.");
            ImGui::End();
            return;
        }

        ImGui::Separator();
        if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen))
        {
            Transform& transform = registry.Get<Transform>(entity);
            ImGui::DragFloat3("Position", &transform.Position.x, 0.05f);
            DrawResetContextItem(transform.Position, Math::Vector3{0.0f, 0.0f, 0.0f});

            SyncRotationCache(entity, transform.Rotation);
            if (ImGui::DragFloat3("Rotation (deg)", &m_RotationEulerDegrees.x, 0.5f, -360.0f, 360.0f))
            {
                const Math::Quaternion rotation = Math::Quaternion(glm::radians(m_RotationEulerDegrees));
                if (glm::dot(rotation, rotation) > 1e-8f)
                    transform.Rotation = glm::normalize(rotation);
                m_RotationEntity = entity;
            }
            if (ImGui::BeginPopupContextItem())
            {
                if (ImGui::MenuItem("Reset"))
                {
                    transform.Rotation = Math::Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
                    m_RotationEntity = entity;
                    m_RotationEulerDegrees = {};
                }
                ImGui::EndPopup();
            }

            ImGui::DragFloat3("Scale", &transform.Scale.x, 0.05f);
            DrawResetContextItem(transform.Scale, Math::Vector3{1.0f, 1.0f, 1.0f});

            if (ImGui::SmallButton("Reset Transform"))
            {
                transform.Position = Math::Vector3{0.0f, 0.0f, 0.0f};
                transform.Rotation = Math::Quaternion(1.0f, 0.0f, 0.0f, 0.0f);
                transform.Scale = Math::Vector3{1.0f, 1.0f, 1.0f};
                m_RotationEntity = entity;
                m_RotationEulerDegrees = {};
            }
            ImGui::SetItemTooltip("Reset position, rotation and scale to defaults.");
        }

        ImGui::Separator();
        const Entity parent = scene.GetParent(entity);
        const std::string parentLabel = parent ? GetEntityDisplayName(scene, parent) : "None";
        if (ImGui::BeginCombo("Parent", parentLabel.c_str()))
        {
            if (ImGui::Selectable("None", !parent))
                (void)scene.Detach(entity);
            for (const Entity candidate : scene.GetEntities())
            {
                // Skip self and descendants; Scene::SetParent would reject those parentings.
                if (IsEntityOrAncestor(scene, entity, candidate))
                    continue;
                ImGui::PushID(static_cast<int>(candidate.GetIndex()));
                const std::string label = GetEntityDisplayName(scene, candidate) + " (" +
                    GetEntityHandleLabel(candidate) + ")";
                if (ImGui::Selectable(label.c_str(), candidate == parent))
                    (void)scene.SetParent(entity, candidate);
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }

        const Math::Vector3 worldPosition(scene.GetWorldTransform(entity)[3]);
        ImGui::Text("World position: %.2f, %.2f, %.2f", worldPosition.x, worldPosition.y, worldPosition.z);

        if (context.Viewport)
        {
            if (ImGui::Button("Focus in Viewport"))
            {
                context.Viewport->CancelInteraction();
                context.Viewport->GetCamera().Focus(worldPosition, 1.5f);
            }
            ImGui::SetItemTooltip("Move the editor camera to frame the selected entity.");
        }

        ImGui::Separator();
        DrawRenderableInspector(context, entity);
        DrawCameraInspector(context, entity);

        ImGui::End();
    }
}
