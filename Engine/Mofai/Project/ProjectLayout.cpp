#include "ProjectLayout.h"

#include <initializer_list>
#include <system_error>
#include <vector>

namespace Mofai
{
    namespace
    {
        std::filesystem::path PickExistingDirectory(
            const std::filesystem::path& projectRoot,
            std::initializer_list<const char*> candidates)
        {
            if (projectRoot.empty())
                return {};
            for (const char* candidate : candidates)
            {
                const std::filesystem::path relative = std::filesystem::path{candidate}.lexically_normal();
                std::error_code error;
                if (std::filesystem::is_directory(projectRoot / relative, error) && !error)
                    return relative;
            }
            return {};
        }

        std::filesystem::path ResolveDirectory(
            const std::filesystem::path& configured,
            const std::filesystem::path& projectRoot,
            std::initializer_list<const char*> existingCandidates,
            const char* fallback)
        {
            if (!configured.empty())
                return configured.lexically_normal();
            const std::filesystem::path detected = PickExistingDirectory(projectRoot, existingCandidates);
            if (!detected.empty())
                return detected;
            return std::filesystem::path{fallback}.lexically_normal();
        }
    }

    bool ValidateProjectResourceDirectory(
        const std::filesystem::path& directory,
        std::string_view label,
        std::string* error)
    {
        if (error)
            error->clear();
        if (directory.empty())
            return true;
        std::string pathError;
        if (!ValidateAssetRelativePath(directory, &pathError))
        {
            if (error)
                *error = std::string{label} + " must be a relative directory inside the project root: " + pathError;
            return false;
        }
        return true;
    }

    ProjectResourceLocations ResolveProjectLocations(
        const ProjectSettings& settings,
        const std::filesystem::path& projectRoot)
    {
        ProjectResourceLocations locations;
        locations.Materials = ResolveDirectory(
            settings.MaterialsDirectory, projectRoot,
            {"materials", "Materials", "assets/materials", "Assets/Materials", "Assets/materials"},
            "assets/materials");
        locations.Shaders = ResolveDirectory(
            settings.ShadersDirectory, projectRoot,
            {"shaders", "Shaders", "assets/shaders", "Assets/Shaders", "Assets/shaders"},
            "assets/shaders");
        locations.Textures = ResolveDirectory(
            settings.TexturesDirectory, projectRoot,
            {"textures", "Textures", "assets/textures", "Assets/Textures", "Assets/textures"},
            "assets/textures");
        locations.Models = ResolveDirectory(
            settings.ModelsDirectory, projectRoot,
            {"models", "Models", "assets/models", "Assets/Models", "Assets/models"},
            "assets/models");
        if (!settings.ScenesDirectory.empty())
        {
            locations.Scenes = settings.ScenesDirectory.lexically_normal();
        }
        else
        {
            locations.Scenes = PickExistingDirectory(
                projectRoot, {"scenes", "Scenes", "scene", "Scene", "assets/scenes", "Assets/Scenes"});
        }
        locations.Scripts = ResolveDirectory(
            settings.ScriptsDirectory, projectRoot,
            {"scripts", "Scripts", "src", "Source", "source", "assets/scripts", "Assets/Scripts"},
            "src");
        locations.Terrain = ResolveDirectory(
            settings.TerrainDirectory, projectRoot,
            {"terrain", "Terrain", "assets/terrain", "Assets/Terrain"},
            "assets/terrain");
        locations.Build = std::filesystem::path{DefaultProjectBuildDirectory};
        return locations;
    }

    bool ValidateProjectBuildDirectory(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& buildDirectory,
        std::filesystem::path& outResolved,
        std::string* error)
    {
        if (error)
            error->clear();
        outResolved.clear();
        if (projectRoot.empty())
        {
            if (error)
                *error = "A project root is required to validate the build directory.";
            return false;
        }
        std::error_code filesystemError;
        const std::filesystem::path canonicalRoot =
            std::filesystem::weakly_canonical(projectRoot, filesystemError);
        if (filesystemError || canonicalRoot.empty())
        {
            if (error)
                *error = "Project root could not be resolved: " + projectRoot.string();
            return false;
        }
        const std::filesystem::path effective = buildDirectory.empty()
            ? std::filesystem::path{DefaultProjectBuildDirectory}
            : buildDirectory;
        if (effective.is_relative())
        {
            std::string pathError;
            if (!ValidateAssetRelativePath(effective, &pathError))
            {
                if (error)
                    *error = "Build directory must stay inside the project root: " + pathError;
                return false;
            }
        }
        const std::filesystem::path candidate = effective.is_absolute()
            ? effective
            : (canonicalRoot / effective);
        const std::filesystem::path canonicalCandidate =
            std::filesystem::weakly_canonical(candidate, filesystemError);
        if (filesystemError || canonicalCandidate.empty())
        {
            if (error)
                *error = "Build directory could not be resolved: " + candidate.string();
            return false;
        }
        const std::filesystem::path relative =
            canonicalCandidate.lexically_relative(canonicalRoot).lexically_normal();
        if (relative.empty() || relative == "." || relative.is_absolute() ||
            *relative.begin() == "..")
        {
            if (error)
                *error = "Build directory must resolve inside the project root: " +
                    canonicalCandidate.string();
            return false;
        }
        outResolved = canonicalCandidate;
        return true;
    }

    std::filesystem::path GetProjectCMakeListsFile(const std::filesystem::path& projectRoot)
    {
        if (projectRoot.empty())
            return {};
        return (projectRoot / "CMakeLists.txt").lexically_normal();
    }

    std::filesystem::path GetProjectBuildDirectory(const std::filesystem::path& projectRoot)
    {
        if (projectRoot.empty())
            return {};
        return (projectRoot / DefaultProjectBuildDirectory).lexically_normal();
    }

    std::filesystem::path MakeProjectRelativeReference(
        const std::filesystem::path& fromFile,
        const std::filesystem::path& targetFile)
    {
        const std::filesystem::path fromDir = fromFile.parent_path().lexically_normal();
        const std::filesystem::path target = targetFile.lexically_normal();
        if (target.empty())
            return {};

        std::vector<std::filesystem::path> fromComponents;
        std::vector<std::filesystem::path> targetComponents;
        for (const auto& component : fromDir)
        {
            if (!component.empty() && component != ".")
                fromComponents.push_back(component);
        }
        for (const auto& component : target)
        {
            if (!component.empty() && component != ".")
                targetComponents.push_back(component);
        }

        std::size_t common = 0;
        while (common < fromComponents.size() && common < targetComponents.size() &&
               fromComponents[common] == targetComponents[common])
        {
            ++common;
        }

        std::filesystem::path result;
        for (std::size_t index = common; index < fromComponents.size(); ++index)
            result /= "..";
        for (std::size_t index = common; index < targetComponents.size(); ++index)
            result /= targetComponents[index];
        if (result.empty())
            result = target.filename();
        return result.lexically_normal();
    }
}
