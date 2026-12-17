#pragma once

#include "BuildSystem.h"

#include <filesystem>

namespace Artnae::Scripting
{
    class ScriptEngine
    {
    public:
        explicit ScriptEngine(std::filesystem::path projectDirectory);
        [[nodiscard]] BuildResult BuildCurrentProject();

    private:
        std::filesystem::path m_ProjectDirectory;
        BuildSystem m_BuildSystem;
    };
}
