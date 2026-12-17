#include "ScriptEngine.h"

namespace Artnae::Scripting
{
    ScriptEngine::ScriptEngine(std::filesystem::path projectDirectory)
        : m_ProjectDirectory(std::move(projectDirectory)) {}

    BuildResult ScriptEngine::BuildCurrentProject()
    {
        return m_BuildSystem.Build(m_ProjectDirectory / "build", m_ProjectDirectory);
    }
}
