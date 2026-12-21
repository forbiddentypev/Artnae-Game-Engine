#include "SceneHierarchyPanel.h"
#include "Editor.h"
#include "EditorDock.h"
#include "EditorSelection.h"
#include "ViewportController.h"

#include <imgui.h>

#include <string>

namespace Artnae::Editor
{
    void SceneHierarchyPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ActiveScene || !context.Selection)
        {
            ImGui::TextUnformatted("No active scene.");
            ImGui::End();
            return;
        }

        if (ImGui::Button("Create Entity...") && context.Owner)
            context.Owner->ShowObjectCreationWindow();
        ImGui::SameLine();
        if (ImGui::Button("Delete Selected") && *context.Selection)
        {
            if (context.ActiveScene->DestroyEntity(*context.Selection))
                *context.Selection = {};
        }
        ImGui::Separator();

        for (const Entity entity : context.ActiveScene->GetEntities())
        {
            if (!context.ActiveScene->GetRegistry().IsAlive(entity))
                continue;
            if (!context.ActiveScene->GetParent(entity))
                DrawEntity(context, entity);
        }
        ImGui::End();
    }

    void SceneHierarchyPanel::DrawEntity(PanelContext& context, Entity entity)
    {
        Scene& scene = *context.ActiveScene;
        if (!scene.GetRegistry().IsAlive(entity))
            return;

        const auto children = scene.GetChildren(entity);
        const bool leaf = children.empty();
        const std::string label = GetEntityDisplayName(scene, entity);
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow;
        if (leaf)
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if (*context.Selection == entity)
            flags |= ImGuiTreeNodeFlags_Selected;

        ImGui::PushID(static_cast<int>(entity.GetIndex()));
        const bool open = ImGui::TreeNodeEx("##entity", flags, "%s", label.c_str());
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s\nEntity %s", label.c_str(), GetEntityHandleLabel(entity).c_str());
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) || ImGui::IsItemClicked(ImGuiMouseButton_Right))
            *context.Selection = entity;

        bool destroyed = false;
        if (ImGui::BeginPopupContextItem("##hierarchy_context"))
        {
            if (ImGui::MenuItem("Focus in Viewport", nullptr, false, context.Viewport != nullptr))
            {
                context.Viewport->CancelInteraction();
                context.Viewport->GetCamera().Focus(Math::Vector3(scene.GetWorldTransform(entity)[3]), 1.5f);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete"))
            {
                destroyed = scene.DestroyEntity(entity);
                if (destroyed && *context.Selection == entity)
                    *context.Selection = {};
            }
            ImGui::EndPopup();
        }

        if (destroyed)
        {
            if (!leaf && open)
                ImGui::TreePop();
            ImGui::PopID();
            return;
        }
        if (!leaf && open)
        {
            for (const Entity child : children)
                DrawEntity(context, child);
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}
