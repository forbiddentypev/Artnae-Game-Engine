#include "AssetTreePanel.h"

#include <imgui.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace Artnae::Editor
{
    void AssetTreePanel::Render(PanelContext& context)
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
            ImGui::TextUnformatted("No project asset root.");
            ImGui::End();
            return;
        }

        ImGui::InputText("Filter", m_Filter, sizeof(m_Filter));
        std::vector<std::string> directories;
        for (const AssetInfo& asset : context.Assets->GetAssets())
        {
            auto directory = asset.RelativePath.parent_path();
            while (!directory.empty() && directory != ".")
            {
                directories.push_back(directory.generic_string());
                directory = directory.parent_path();
            }
        }
        std::sort(directories.begin(), directories.end());
        directories.erase(std::unique(directories.begin(), directories.end()), directories.end());
        const std::string_view filter{m_Filter};
        for (const std::string& directory : directories)
        {
            if (!filter.empty() && directory.find(filter) == std::string::npos)
                continue;
            ImGui::BulletText("%s", directory.c_str());
        }
        ImGui::End();
    }
}
