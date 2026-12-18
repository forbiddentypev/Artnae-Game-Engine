#include "Project.h"

#include <algorithm>

namespace Artnae
{
    bool Project::IsValid() const noexcept
    {
        return m_Registry.IsInitialized() && !m_Root.empty() && !m_ProjectFilePath.empty();
    }

    const std::filesystem::path& Project::GetDatabasePath() const noexcept
    {
        return m_Registry.GetDatabasePath();
    }

    std::vector<std::string> Project::GetWarnings() const
    {
        std::vector<std::string> warnings = m_Warnings;
        for (const std::string& warning : m_Registry.GetWarnings())
        {
            if (std::find(warnings.begin(), warnings.end(), warning) == warnings.end())
                warnings.push_back(warning);
        }
        return warnings;
    }
}
