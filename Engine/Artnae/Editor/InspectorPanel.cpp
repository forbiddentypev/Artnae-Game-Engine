#include "InspectorPanel.h"
#include "EditorDock.h"
#include "EditorSelection.h"
#include "ViewportController.h"

#include <Runtime/RuntimeComponents.h>
#include <Navigation/Navigation.h>
#include <Animation/Animation.h>
#include <Audio/Audio.h>
#include <Particles/Particles.h>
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

        void DrawAudioSourceInspector(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (!registry.Has<AudioSourceComponent>(entity) ||
                !ImGui::CollapsingHeader("Audio Source", ImGuiTreeNodeFlags_DefaultOpen))
                return;

            AudioSourceComponent& source = registry.Get<AudioSourceComponent>(entity);
            const AssetRecord* selected = context.Assets ? context.Assets->Find(source.Clip) : nullptr;
            const std::string current = selected ? selected->RelativePath.filename().string()
                : (source.Clip.IsValid() ? source.Clip.ToString() : "Select audio clip...");
            if (ImGui::BeginCombo("Clip", current.c_str()))
            {
                if (context.Assets)
                {
                    for (const AssetRecord& record : context.Assets->GetRecords())
                    {
                        if (record.Type != AssetType::Audio)
                            continue;
                        const std::string label = record.RelativePath.generic_string();
                        if (ImGui::Selectable(label.c_str(), source.Clip == record.Id))
                        {
                            source.Clip = record.Id;
                            source.Playback = AudioPlayback::Stopped;
                        }
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SliderFloat("Volume", &source.Volume, 0.0f, 2.0f);
            ImGui::SliderFloat("Pitch", &source.Pitch, 0.1f, 3.0f);
            ImGui::Checkbox("Loop", &source.Loop);
            ImGui::Checkbox("Spatial", &source.Spatial);
            if (source.Spatial)
            {
                ImGui::DragFloat("Reference distance", &source.ReferenceDistance, 0.05f, 0.01f, 10000.0f);
                ImGui::DragFloat("Maximum distance", &source.MaxDistance, 0.5f, source.ReferenceDistance, 100000.0f);
                ImGui::DragFloat("Rolloff", &source.Rolloff, 0.05f, 0.0f, 20.0f);
            }
            ImGui::BeginDisabled(!source.Clip.IsValid());
            if (ImGui::Button("Play")) source.Play();
            ImGui::SameLine();
            if (ImGui::Button("Pause")) source.Pause();
            ImGui::SameLine();
            if (ImGui::Button("Stop")) source.Stop();
            ImGui::EndDisabled();
        }

        void DrawAnimatorInspector(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (!registry.Has<AnimatorComponent>(entity) ||
                !ImGui::CollapsingHeader("Animator", ImGuiTreeNodeFlags_DefaultOpen))
                return;

            AnimatorComponent& animator = registry.Get<AnimatorComponent>(entity);
            if (registry.Has<RenderableComponent>(entity))
            {
                const AssetId renderableModel = registry.Get<RenderableComponent>(entity).Model;
                if (animator.Model != renderableModel)
                {
                    ImGui::TextColored(ImVec4{1.0f, 0.55f, 0.35f, 1.0f},
                        "Animator model must match the Renderable model.");
                    if (ImGui::SmallButton("Use Renderable Model"))
                    {
                        animator.Model = renderableModel;
                        animator.ClipName.clear();
                        animator.Time = 0.0f;
                    }
                }
            }
            const AssetRecord* selected = context.Assets ? context.Assets->Find(animator.Model) : nullptr;
            const std::string modelName = selected ? selected->RelativePath.generic_string()
                : (animator.Model.IsValid() ? animator.Model.ToString() : "Select model...");
            ImGui::Text("Animation model: %s", modelName.c_str());
            const char* currentClip = animator.ClipName.empty() ? "Select animation clip..."
                : animator.ClipName.c_str();
            if (ImGui::BeginCombo("Animation clip", currentClip))
            {
                if (context.Assets && animator.Model.IsValid())
                {
                    ResourceManager resources;
                    resources.Initialize(context.Assets, context.Assets->GetRoot());
                    std::string error;
                    const ResourceHandle modelHandle =
                        resources.LoadAsset<ModelData>(animator.Model, &error);
                    const ModelData* model = resources.Get<ModelData>(modelHandle);
                    if (model)
                    {
                        for (const AnimationClip& clip : model->Animations)
                        {
                            if (ImGui::Selectable(clip.Name.c_str(), animator.ClipName == clip.Name))
                            {
                                animator.ClipName = clip.Name;
                                animator.Time = 0.0f;
                            }
                        }
                        if (model->Animations.empty())
                            ImGui::TextDisabled("This model has no animation clips.");
                    }
                    else
                    {
                        ImGui::TextWrapped("Could not load animation model: %s", error.c_str());
                    }
                    if (modelHandle)
                        (void)resources.Release(modelHandle);
                }
                else
                {
                    ImGui::TextDisabled("Assign a model to the Renderable component first.");
                }
                ImGui::EndCombo();
            }
            ImGui::SliderFloat("Speed", &animator.Speed, -4.0f, 4.0f);
            ImGui::Checkbox("Loop animation", &animator.Loop);
            ImGui::Checkbox("Playing", &animator.Playing);
            ImGui::DragFloat("Time", &animator.Time, 0.01f, 0.0f, 100000.0f);
            if (!animator.RuntimeClip && animator.Model.IsValid())
                ImGui::TextDisabled("Clip binding is resolved when the scene runtime starts.");
        }

        void DrawParticleEmitterInspector(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (!registry.Has<ParticleEmitterComponent>(entity) ||
                !ImGui::CollapsingHeader("Particle Emitter", ImGuiTreeNodeFlags_DefaultOpen))
                return;
            ParticleEmitterComponent& emitter = registry.Get<ParticleEmitterComponent>(entity);
            ImGui::Checkbox("Emitting", &emitter.Playing);
            ImGui::SliderFloat("Emission rate", &emitter.EmissionRate, 0.0f, 200.0f, "%.1f / s");
            ImGui::SliderFloat("Lifetime", &emitter.Lifetime, 0.05f, 30.0f, "%.2f s");
            ImGui::SliderFloat("Particle size", &emitter.Size, 0.01f, 2.0f);
            int maximum = static_cast<int>(emitter.MaxParticles);
            if (ImGui::SliderInt("Maximum particles", &maximum, 1, 4096))
                emitter.MaxParticles = static_cast<std::uint32_t>(maximum);
            ImGui::DragFloat3("Velocity", &emitter.Velocity.x, 0.05f);
            ImGui::DragFloat3("Acceleration", &emitter.Acceleration.x, 0.05f);
            ImGui::ColorEdit4("Start color", &emitter.StartColor.x);
            ImGui::ColorEdit4("End color", &emitter.EndColor.x);
        }

        void DrawAddComponentMenu(PanelContext& context, Entity entity)
        {
            auto& registry = context.ActiveScene->GetRegistry();
            if (ImGui::Button("Add Component"))
                ImGui::OpenPopup("Add Component Menu");
            if (!ImGui::BeginPopup("Add Component Menu"))
                return;
            if (!registry.Has<CameraComponent>(entity) && ImGui::MenuItem("Camera"))
                registry.Emplace<CameraComponent>(entity);
            if (!registry.Has<AudioSourceComponent>(entity) && ImGui::MenuItem("Audio Source"))
                registry.Emplace<AudioSourceComponent>(entity);
            if (!registry.Has<AudioListenerComponent>(entity) && ImGui::MenuItem("Audio Listener"))
                registry.Emplace<AudioListenerComponent>(entity);
            if (registry.Has<RenderableComponent>(entity) && !registry.Has<AnimatorComponent>(entity) &&
                ImGui::MenuItem("Animator"))
            {
                AnimatorComponent animator;
                animator.Model = registry.Get<RenderableComponent>(entity).Model;
                registry.Emplace<AnimatorComponent>(entity, std::move(animator));
            }
            if (!registry.Has<ParticleEmitterComponent>(entity) && ImGui::MenuItem("Particle Emitter"))
                registry.Emplace<ParticleEmitterComponent>(entity);
            if (!registry.Has<NavigationAgentComponent>(entity) && ImGui::MenuItem("Navigation Agent"))
                registry.Emplace<NavigationAgentComponent>(entity);
            ImGui::EndPopup();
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
        DrawAudioSourceInspector(context, entity);
        DrawAnimatorInspector(context, entity);
        DrawParticleEmitterInspector(context, entity);
        if (registry.Has<NavigationAgentComponent>(entity))
        {
            auto& agent = registry.Get<NavigationAgentComponent>(entity);
            ImGui::SeparatorText("Navigation Agent");
            ImGui::DragFloat3("Destination", &agent.Destination.x, 0.1f);
            ImGui::DragFloat("Move Speed", &agent.Speed, 0.1f, 0.0f, 100.0f);
            ImGui::Checkbox("Navigation Enabled", &agent.Enabled);
        }
        ImGui::Separator();
        DrawAddComponentMenu(context, entity);

        ImGui::End();
    }
}
