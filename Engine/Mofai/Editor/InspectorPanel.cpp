#include "InspectorPanel.h"
#include "EditorDock.h"
#include "Editor.h"
#include "EditorSelection.h"
#include "MaterialAuthoring.h"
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
#include <system_error>
#include <string>

namespace Mofai::Editor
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

        ImU32 MaterialColorToImU32(const MaterialColor4& color)
        {
            return IM_COL32(
                static_cast<int>(std::clamp(color.x, 0.0f, 1.0f) * 255.0f + 0.5f),
                static_cast<int>(std::clamp(color.y, 0.0f, 1.0f) * 255.0f + 0.5f),
                static_cast<int>(std::clamp(color.z, 0.0f, 1.0f) * 255.0f + 0.5f),
                static_cast<int>(std::clamp(color.w, 0.0f, 1.0f) * 255.0f + 0.5f));
        }

        std::filesystem::path TextureReferenceFor(
            const std::filesystem::path& root,
            const std::filesystem::path& materialRelativePath,
            const std::filesystem::path& targetRelativePath)
        {
            std::error_code error;
            auto relative = std::filesystem::relative(
                root / targetRelativePath,
                root / materialRelativePath.parent_path(), error);
            if (error || relative.empty())
                relative = targetRelativePath;
            return relative.lexically_normal();
        }
    }

    InspectorPanel::~InspectorPanel()
    {
        ReleaseGraphicsResources();
    }

    void InspectorPanel::ReleaseGraphicsResources(Renderer& renderer) noexcept
    {
        m_PreviewIcons.Release(renderer);
    }

    void InspectorPanel::ReleaseGraphicsResources() noexcept
    {
        m_PreviewIcons.Release();
    }

    void InspectorPanel::LoadMaterialEditor(
        const AssetRegistry& registry,
        const AssetId& materialAsset)
    {
        m_MaterialEditorAsset = materialAsset;
        m_MaterialEditorLoaded = false;
        m_MaterialEditorDirty = false;
        m_MaterialEditorErrorReported = false;
        m_MaterialEditorError.clear();
        m_MaterialEditorSourcePath.clear();
        m_MaterialEditorData = {};
        const AssetRecord* record = registry.Find(materialAsset);
        if (!record || record->Type != AssetType::Material)
        {
            m_MaterialEditorError = "Material asset is not registered.";
            m_MaterialEditorErrorReported = true;
            return;
        }
        m_MaterialEditorSourcePath = registry.GetRoot() / record->RelativePath;
        if (!ReadMaterialAsset(registry, materialAsset, m_MaterialEditorData, &m_MaterialEditorError))
        {
            m_MaterialEditorErrorReported = true;
            return;
        }
        m_MaterialEditorLoaded = true;
    }

    void InspectorPanel::DrawMaterialPreview(
        PanelContext& context,
        const std::filesystem::path& materialRelativePath)
    {
        const ImVec2 size(168.0f, 92.0f);
        const ImVec2 min = ImGui::GetCursorScreenPos();
        const ImVec2 max(min.x + size.x, min.y + size.y);
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        drawList->AddRectFilled(min, max, IM_COL32(28, 24, 21, 255), 6.0f);
        const MaterialColor4 previewColor{
            m_MaterialEditorData.Tint.x,
            m_MaterialEditorData.Tint.y,
            m_MaterialEditorData.Tint.z,
            m_MaterialEditorData.Opacity};
        drawList->AddRectFilled(
            ImVec2(min.x + 4.0f, min.y + 4.0f),
            ImVec2(max.x - 4.0f, max.y - 4.0f),
            MaterialColorToImU32(previewColor), 4.0f);

        AssetRegistry* registry = context.Assets;
        Renderer* renderer = context.ActiveRenderer && context.ActiveRenderer->IsReady()
            ? context.ActiveRenderer
            : nullptr;
        const std::filesystem::path texturePath = ResolveProjectTexturePath(
            materialRelativePath, m_MaterialEditorData.Texture,
            registry ? registry->GetRoot() : std::filesystem::path{});
        const AssetRecord* textureRecord = registry && !texturePath.empty()
            ? registry->FindByPath(texturePath)
            : nullptr;
        TextureView view;
        if (renderer && textureRecord &&
            m_PreviewIcons.GetThumbnailView(*renderer, registry->GetRoot(), *textureRecord, view))
        {
            drawList->AddImage(
                ImTextureRef{static_cast<ImTextureID>(view.Texture)},
                ImVec2(min.x + 4.0f, min.y + 4.0f),
                ImVec2(max.x - 4.0f, max.y - 4.0f),
                ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f),
                MaterialColorToImU32(previewColor));
        }
        // A soft highlight suggests the metallic/roughness response of the edited material.
        const float gloss = 1.0f - std::clamp(m_MaterialEditorData.Roughness, 0.0f, 1.0f);
        const float metal = std::clamp(m_MaterialEditorData.Metallic, 0.0f, 1.0f);
        const ImU32 highlight = IM_COL32(
            255, 250, 235,
            static_cast<int>((0.08f + 0.45f * gloss * (0.4f + 0.6f * metal)) * 255.0f));
        drawList->AddCircleFilled(
            ImVec2(min.x + size.x * 0.72f, min.y + size.y * 0.32f),
            size.y * 0.16f, highlight, 20);
        drawList->AddRect(min, max, IM_COL32(128, 80, 46, 200), 6.0f);
        ImGui::Dummy(size);
        ImGui::TextDisabled("Material preview (base color, texture, gloss)");
    }

    void InspectorPanel::DrawMaterialEditor(PanelContext& context, RenderableComponent& renderable)
    {
        if (!context.Assets || !context.Assets->IsInitialized() ||
            !renderable.Material.IsValid())
            return;
        AssetRegistry& registry = *context.Assets;
        const AssetRecord* record = registry.Find(renderable.Material);
        if (!record || record->Type != AssetType::Material)
            return;
        const std::filesystem::path sourcePath = registry.GetRoot() / record->RelativePath;
        if (!m_MaterialEditorLoaded || m_MaterialEditorAsset != record->Id ||
            m_MaterialEditorSourcePath != sourcePath)
            LoadMaterialEditor(registry, record->Id);
        if (!ImGui::CollapsingHeader("Material", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        const AssetId materialId = record->Id;
        const std::filesystem::path materialRelativePath = record->RelativePath;
        ImGui::TextDisabled("%s", materialRelativePath.generic_string().c_str());
        if (!m_MaterialEditorLoaded)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "Could not load material: %s",
                m_MaterialEditorError.c_str());
            if (ImGui::Button("Retry"))
                LoadMaterialEditor(registry, materialId);
            return;
        }

        bool changed = false;
        DrawMaterialPreview(context, materialRelativePath);
        changed = ImGui::ColorEdit3("Base color", &m_MaterialEditorData.Tint.x) || changed;
        changed = ImGui::SliderFloat("Opacity", &m_MaterialEditorData.Opacity, 0.0f, 1.0f) || changed;
        changed = ImGui::ColorEdit3("Emissive", &m_MaterialEditorData.Emissive.x) || changed;
        changed = ImGui::SliderFloat("Metallic", &m_MaterialEditorData.Metallic, 0.0f, 1.0f) || changed;
        changed = ImGui::SliderFloat("Roughness", &m_MaterialEditorData.Roughness, 0.0f, 1.0f) || changed;

        const auto drawTextureCombo = [&](const char* label, std::filesystem::path& reference) {
            const std::filesystem::path currentPath = reference.empty() ? std::filesystem::path{}
                : ResolveProjectTexturePath(materialRelativePath, reference, registry.GetRoot());
            const std::string current = reference.empty() ? "None"
                : (currentPath.empty() ? reference.generic_string() : currentPath.generic_string());
            bool comboChanged = false;
            if (ImGui::BeginCombo(label, current.c_str()))
            {
                if (ImGui::Selectable("None", reference.empty()))
                {
                    if (!reference.empty())
                    {
                        reference.clear();
                        comboChanged = true;
                    }
                }
                for (const AssetRecord& asset : registry.GetRecords())
                {
                    if (asset.Type != AssetType::Texture)
                        continue;
                    const bool selected = asset.RelativePath == currentPath;
                    const std::string itemLabel = asset.RelativePath.generic_string();
                    if (ImGui::Selectable(itemLabel.c_str(), selected) && !selected)
                    {
                        reference = TextureReferenceFor(
                            registry.GetRoot(), materialRelativePath, asset.RelativePath);
                        comboChanged = true;
                    }
                }
                ImGui::EndCombo();
            }
            return comboChanged;
        };
        changed = drawTextureCombo("Base color texture", m_MaterialEditorData.Texture) || changed;
        changed = drawTextureCombo("Normal map", m_MaterialEditorData.NormalMap) || changed;
        if (changed)
            m_MaterialEditorDirty = true;

        if (m_MaterialEditorDirty)
        {
            ImGui::TextColored(ImVec4(1.0f, 0.71f, 0.31f, 1.0f), "Unsaved material changes");
            if (ImGui::Button("Apply Material"))
            {
                std::string error;
                if (SaveMaterialAsset(registry, materialId, m_MaterialEditorData, &error))
                {
                    m_MaterialEditorDirty = false;
                    m_MaterialEditorError.clear();
                    m_MaterialEditorErrorReported = false;
                    if (context.Owner)
                        context.Owner->NotifyMaterialChanged();
                    if (context.ConsoleMessages)
                        context.ConsoleMessages->push_back(
                            "Applied material: " + materialRelativePath.generic_string());
                }
                else
                {
                    m_MaterialEditorError = error;
                    m_MaterialEditorErrorReported = true;
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Revert Material"))
                LoadMaterialEditor(registry, materialId);
        }
        else
        {
            ImGui::TextDisabled("Material is saved.");
        }
        if (m_MaterialEditorErrorReported && !m_MaterialEditorError.empty())
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s", m_MaterialEditorError.c_str());
        if (ImGui::Button("Reload Material File"))
            LoadMaterialEditor(registry, materialId);
    }

    void InspectorPanel::DrawRenderableInspector(PanelContext& context, Entity entity)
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
        if (context.Assets && context.Assets->IsInitialized())
        {
            if (ImGui::BeginCombo("Assign material", material.c_str()))
            {
                for (const AssetRecord& record : context.Assets->GetRecords())
                {
                    if (record.Type != AssetType::Material)
                        continue;
                    const std::string label = record.RelativePath.generic_string();
                    const bool selected = renderable.Material == record.Id;
                    if (ImGui::Selectable(label.c_str(), selected) && !selected)
                    {
                        renderable.Material = record.Id;
                        LoadMaterialEditor(*context.Assets, record.Id);
                        if (context.Owner)
                            context.Owner->NotifyMaterialChanged();
                    }
                }
                ImGui::EndCombo();
            }
            if (ImGui::Button("New Material..."))
                m_RequestNewMaterialPopup = true;
            if (m_RequestNewMaterialPopup)
            {
                ImGui::OpenPopup("Create Material##Inspector");
                m_RequestNewMaterialPopup = false;
            }
            if (ImGui::BeginPopupModal("Create Material##Inspector", nullptr,
                    ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::TextUnformatted("Create a new material asset and assign it to this entity.");
                ImGui::InputText("Asset path", m_NewMaterialPath, sizeof(m_NewMaterialPath));
                ImGui::TextDisabled("The .artmat extension is added when omitted.");
                if (ImGui::Button("Create"))
                {
                    MaterialFileData data;
                    AssetId created;
                    std::string error;
                    if (CreateMaterialAsset(*context.Assets, m_NewMaterialPath, data, created, &error))
                    {
                        renderable.Material = created;
                        LoadMaterialEditor(*context.Assets, created);
                        if (context.Owner)
                            context.Owner->NotifyMaterialChanged();
                        if (context.ConsoleMessages)
                            context.ConsoleMessages->push_back("Created material: " + std::string{m_NewMaterialPath});
                        ImGui::CloseCurrentPopup();
                    }
                    else
                    {
                        m_MaterialEditorError = error;
                        m_MaterialEditorErrorReported = true;
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();
                if (m_MaterialEditorErrorReported && !m_MaterialEditorError.empty())
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "%s",
                        m_MaterialEditorError.c_str());
                ImGui::EndPopup();
            }
        }
        ImGui::DragScalar("Mesh index", ImGuiDataType_U32, &renderable.MeshIndex, 0.1f, nullptr, nullptr, "%u");
        ImGui::Checkbox("Visible", &renderable.Visible);
        ImGui::Checkbox("Cast shadows", &renderable.CastShadows);
        ImGui::BeginDisabled();
        bool skinned = renderable.Skinned;
        ImGui::Checkbox("Skinned", &skinned);
        ImGui::EndDisabled();
        DrawMaterialEditor(context, renderable);
    }

    namespace
    {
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
        m_PreviewIcons.BeginFrame();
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
