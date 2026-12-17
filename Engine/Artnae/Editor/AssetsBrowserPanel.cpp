#include "AssetsBrowserPanel.h"
#include "CodeEditorPanel.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <string_view>

namespace Artnae::Editor
{
    namespace
    {
        bool ContainsIgnoreCase(std::string_view text, std::string_view filter)
        {
            return std::search(text.begin(), text.end(), filter.begin(), filter.end(),
                [](unsigned char left, unsigned char right) {
                    return std::tolower(left) == std::tolower(right);
                }) != text.end();
        }

        const char* TypeName(AssetType type) noexcept
        {
            switch (type)
            {
                case AssetType::Scene: return "Scene";
                case AssetType::Shader: return "Shader";
                case AssetType::Material: return "Material";
                case AssetType::Texture: return "Texture";
                case AssetType::Model: return "Model";
                case AssetType::Audio: return "Audio";
                case AssetType::Font: return "Font";
                case AssetType::Script: return "Script";
                default: return "File";
            }
        }
    }

    void AssetsBrowserPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.Assets || !context.ProjectRoot || context.ProjectRoot->empty())
        {
            ImGui::TextUnformatted("Choose an asset root in Project Settings.");
            ImGui::End();
            return;
        }

        ImGui::TextWrapped("%s", context.ProjectRoot->string().c_str());
        ImGui::InputText("Filter", m_Filter, sizeof(m_Filter));
        ImGui::Separator();
        for (const AssetInfo& asset : context.Assets->GetAssets())
        {
            const std::string relativePath = asset.RelativePath.generic_string();
            if (!ContainsIgnoreCase(relativePath, m_Filter))
                continue;
            ImGui::PushID(relativePath.c_str());
            ImGui::Selectable(relativePath.c_str());
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && context.CodeEditor && context.ProjectRoot)
            {
                std::string error;
                if (!context.CodeEditor->OpenSource(*context.ProjectRoot / relativePath, &error) && context.ConsoleMessages)
                    context.ConsoleMessages->push_back(error);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s | %llu bytes", TypeName(asset.Type),
                    static_cast<unsigned long long>(asset.Size));
            ImGui::PopID();
        }
        ImGui::End();
    }
}
