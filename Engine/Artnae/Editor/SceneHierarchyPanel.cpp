#include "SceneHierarchyPanel.h"

#include <imgui.h>

#include <string>

namespace Artnae::Editor
{
    void SceneHierarchyPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ActiveScene)
        {
            ImGui::TextUnformatted("No active scene.");
            ImGui::End();
            return;
        }

        if (ImGui::Button("Create Entity"))
            *context.Selection = context.ActiveScene->CreateEntity();
        ImGui::SameLine();
        if (ImGui::Button("Delete Selected") && *context.Selection)
        {
            if (context.ActiveScene->DestroyEntity(*context.Selection))
                *context.Selection = {};
        }
        ImGui::Separator();

        for (const Entity entity : context.ActiveScene->GetEntities())
        {
            if (!context.ActiveScene->GetParent(entity))
                DrawEntity(context, entity);
        }
        ImGui::End();
    }

    void SceneHierarchyPanel::DrawEntity(PanelContext& context, Entity entity)
    {
        const auto children = context.ActiveScene->GetChildren(entity);
        const bool leaf = children.empty();
        const std::string label = "Entity " + std::to_string(entity.GetIndex()) +
            " (" + std::to_string(entity.GetGeneration()) + ")";
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow;
        if (leaf)
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if (*context.Selection == entity)
            flags |= ImGuiTreeNodeFlags_Selected;

        const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
        if (ImGui::IsItemClicked())
            *context.Selection = entity;
        if (!leaf && open)
        {
            for (const Entity child : children)
                DrawEntity(context, child);
            ImGui::TreePop();
        }
    }
}
