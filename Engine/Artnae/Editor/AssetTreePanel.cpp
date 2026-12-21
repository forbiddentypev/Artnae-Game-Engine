#include "AssetTreePanel.h"
#include "EditorDock.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <string_view>
#include <vector>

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
    }

    void AssetTreePanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.Assets || !context.Assets->IsInitialized())
        {
            ImGui::TextUnformatted("No project asset registry.");
            ImGui::End();
            return;
        }

        ImGui::InputText("Filter", m_Filter, sizeof(m_Filter));
        std::map<std::string, std::vector<const AssetRecord*>> directories;
        for (const AssetRecord& record : context.Assets->GetRecords())
        {
            const std::string directory = record.RelativePath.parent_path().empty()
                ? "."
                : record.RelativePath.parent_path().generic_string();
            directories[directory].push_back(&record);
        }
        for (auto& [directory, records] : directories)
        {
            std::sort(records.begin(), records.end(), [](const AssetRecord* left, const AssetRecord* right) {
                return left->RelativePath.filename().generic_string() <
                    right->RelativePath.filename().generic_string();
            });
        }

        const std::string_view filter{m_Filter};
        for (const auto& [directory, records] : directories)
        {
            const bool directoryMatches = filter.empty() || ContainsIgnoreCase(directory, filter);
            bool hasMatchingAsset = directoryMatches;
            if (!hasMatchingAsset)
            {
                for (const AssetRecord* record : records)
                {
                    if (ContainsIgnoreCase(record->RelativePath.generic_string(), filter))
                    {
                        hasMatchingAsset = true;
                        break;
                    }
                }
            }
            if (!hasMatchingAsset)
                continue;

            const std::string label = directory + " (" + std::to_string(records.size()) + ")";
            ImGui::PushID(directory.c_str());
            if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                for (const AssetRecord* record : records)
                {
                    if (!directoryMatches &&
                        !ContainsIgnoreCase(record->RelativePath.generic_string(), filter))
                    {
                        continue;
                    }
                    ImGui::BulletText("%s", record->RelativePath.filename().generic_string().c_str());
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", record->Id.ToString().c_str());
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::End();
    }
}
