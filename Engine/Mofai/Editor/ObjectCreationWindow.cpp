#include "ObjectCreationWindow.h"

#include "Editor.h"
#include "PrimitiveAssets.h"

#include <imgui.h>

#include <string>
#include <utility>

namespace Mofai::Editor
{
    namespace
    {
        constexpr const char* WindowTitle = "Object Creation";
        constexpr float CategoryColumnWidth = 118.0f;
        constexpr float PrimitiveButtonWidth = 132.0f;
        constexpr ImVec4 ErrorColor{1.0f, 0.48f, 0.38f, 1.0f};

        constexpr std::string_view CategoryEmptyMessage(ObjectCategory category) noexcept
        {
            switch (category)
            {
                case ObjectCategory::Objects: return "Select a primitive or create an empty entity.";
                case ObjectCategory::Lights: return "No light objects are available yet.";
                case ObjectCategory::Cameras: return "Create a virtual camera with Transform and projection properties.";
                case ObjectCategory::UI: return "No UI objects are available yet.";
            }
            return "No objects are available.";
        }
    }

    std::string_view GetObjectCategoryName(ObjectCategory category) noexcept
    {
        switch (category)
        {
            case ObjectCategory::Objects: return "Objects";
            case ObjectCategory::Lights: return "Lights";
            case ObjectCategory::Cameras: return "Cameras";
            case ObjectCategory::UI: return "UI";
        }
        return "Unknown";
    }

    void ObjectCreationWindow::Open() noexcept
    {
        m_Open = true;
        m_JustOpened = true;
        m_Category = ObjectCategory::Objects;
        m_Error.clear();
    }

    void ObjectCreationWindow::Close() noexcept
    {
        m_Open = false;
        m_JustOpened = false;
    }

    bool ObjectCreationWindow::CreatePrimitive(PanelContext& context, PrimitiveType type)
    {
        std::string error;
        if (context.Owner && context.Owner->CreatePrimitive(type, &error))
        {
            m_Error.clear();
            m_Open = false;
            return true;
        }
        m_Error = error.empty() ? "Could not create the primitive." : std::move(error);
        return false;
    }

    bool ObjectCreationWindow::CreateEmptyEntity(PanelContext& context)
    {
        std::string error;
        if (context.Owner && context.Owner->CreateEmptyEntity(&error))
        {
            m_Error.clear();
            m_Open = false;
            return true;
        }
        m_Error = error.empty() ? "Could not create an empty entity." : std::move(error);
        return false;
    }

    bool ObjectCreationWindow::CreateCamera3D(PanelContext& context)
    {
        std::string error;
        if (context.Owner && context.Owner->CreateCamera3D(&error))
        {
            m_Error.clear();
            m_Open = false;
            return true;
        }
        m_Error = error.empty() ? "Could not create a Camera3D entity." : std::move(error);
        return false;
    }

    void ObjectCreationWindow::Render(PanelContext& context)
    {
        if (!m_Open)
            return;

        if (m_JustOpened)
        {
            ImGuiViewport* viewport = ImGui::GetMainViewport();
            if (viewport)
            {
                const ImVec2 center{
                    viewport->Pos.x + viewport->Size.x * 0.5f,
                    viewport->Pos.y + viewport->Size.y * 0.5f
                };
                ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2{0.5f, 0.5f});
            }
            ImGui::SetNextWindowSize(ImVec2{430.0f, 286.0f}, ImGuiCond_Always);
            m_JustOpened = false;
        }
        else
        {
            ImGui::SetNextWindowSize(ImVec2{430.0f, 286.0f}, ImGuiCond_FirstUseEver);
        }

        if (!ImGui::Begin(WindowTitle, &m_Open, ImGuiWindowFlags_NoCollapse))
        {
            ImGui::End();
            return;
        }

        // Reserve room for the footer error line and Close button below the two panes.
        const float errorHeight = m_Error.empty() ? 0.0f : ImGui::GetTextLineHeightWithSpacing() * 2.0f;
        const float footerHeight = ImGui::GetFrameHeightWithSpacing() + errorHeight + 4.0f;

        ImGui::BeginChild("##categories", ImVec2{CategoryColumnWidth, -footerHeight}, true);
        ImGui::TextDisabled("Categories");
        ImGui::Separator();
        for (const ObjectCategory category : ObjectCategories)
        {
            const std::string_view name = GetObjectCategoryName(category);
            if (ImGui::Selectable(std::string{name}.c_str(), m_Category == category))
            {
                m_Category = category;
                m_Error.clear();
            }
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("##items", ImVec2{0.0f, -footerHeight}, true);
        if (m_Category == ObjectCategory::Objects)
        {
            ImGui::TextUnformatted("Primitives");
            ImGui::Separator();
            const bool hasOwner = context.Owner != nullptr;
            ImGui::BeginDisabled(!hasOwner);
            int column = 0;
            for (const PrimitiveType type : PrimitiveTypes)
            {
                if (column > 0)
                    ImGui::SameLine();
                const std::string label{GetPrimitiveDisplayName(type)};
                if (ImGui::Button(label.c_str(), ImVec2{PrimitiveButtonWidth, 0.0f}))
                    (void)CreatePrimitive(context, type);
                column = (column + 1) % 2;
            }
            if (column != 0)
                ImGui::NewLine();
            ImGui::Separator();
            if (ImGui::Button("Empty Entity", ImVec2{PrimitiveButtonWidth, 0.0f}))
                (void)CreateEmptyEntity(context);
            ImGui::EndDisabled();
            ImGui::Spacing();
            const std::string hint{CategoryEmptyMessage(m_Category)};
            ImGui::TextDisabled("%s", hint.c_str());
        }
        else if (m_Category == ObjectCategory::Cameras)
        {
            ImGui::TextUnformatted("Cameras");
            ImGui::Separator();
            const bool hasOwner = context.Owner != nullptr;
            ImGui::BeginDisabled(!hasOwner);
            if (ImGui::Button("Camera3D", ImVec2{PrimitiveButtonWidth, 0.0f}))
                (void)CreateCamera3D(context);
            ImGui::EndDisabled();
            ImGui::Spacing();
            const std::string hint{CategoryEmptyMessage(m_Category)};
            ImGui::TextDisabled("%s", hint.c_str());
        }
        else
        {
            const std::string categoryName{GetObjectCategoryName(m_Category)};
            const std::string hint{CategoryEmptyMessage(m_Category)};
            ImGui::TextUnformatted(categoryName.c_str());
            ImGui::Separator();
            ImGui::Spacing();
            ImGui::TextWrapped("%s", hint.c_str());
        }
        ImGui::EndChild();

        if (!m_Error.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ErrorColor);
            ImGui::TextWrapped("%s", m_Error.c_str());
            ImGui::PopStyleColor();
        }
        if (ImGui::Button("Close", ImVec2{90.0f, 0.0f}))
            m_Open = false;

        ImGui::End();
    }
}
