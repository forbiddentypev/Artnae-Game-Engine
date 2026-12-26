#include "ProjectFile.h"

#include "ProjectLayout.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace Mofai
{
    namespace
    {
        constexpr std::string_view ProjectHeader = "mofai_project 1";
        constexpr std::string_view LegacyProjectHeader = "artnae_project 1";
        constexpr std::string_view ProjectHeaderPrefix = "mofai_project ";
        constexpr std::string_view LegacyProjectHeaderPrefix = "artnae_project ";

        void StripCarriageReturn(std::string& line)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
        }

        std::string Trim(std::string_view value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return std::string{value.substr(first, last - first + 1)};
        }

        bool EqualsIgnoreCase(std::string_view left, std::string_view right) noexcept
        {
            if (left.size() != right.size())
                return false;
            for (std::size_t index = 0; index < left.size(); ++index)
            {
                const auto leftCharacter = static_cast<unsigned char>(left[index]);
                const auto rightCharacter = static_cast<unsigned char>(right[index]);
                if (std::tolower(leftCharacter) != std::tolower(rightCharacter))
                    return false;
            }
            return true;
        }

        bool HasProjectExtension(const std::filesystem::path& filePath)
        {
            const std::string extension = filePath.extension().string();
            return EqualsIgnoreCase(extension, ".mofai") || EqualsIgnoreCase(extension, ".art");
        }

        bool IsLegacyProjectExtension(const std::filesystem::path& filePath)
        {
            return EqualsIgnoreCase(filePath.extension().string(), ".art");
        }

        bool ValidateRelativeProjectPath(
            const std::filesystem::path& path,
            std::string_view label,
            std::string* error)
        {
            std::string pathError;
            if (!ValidateAssetRelativePath(path, &pathError))
            {
                if (error)
                    *error = std::string{label} + " must be a relative path inside the project root: " + pathError;
                return false;
            }
            return true;
        }
    }

    bool ProjectFile::ValidateProjectName(std::string_view name, std::string* error)
    {
        if (error)
            error->clear();
        if (name.empty())
        {
            if (error)
                *error = "Project name cannot be empty.";
            return false;
        }
        for (const char character : name)
        {
            const bool allowed =
                (character >= 'A' && character <= 'Z') ||
                (character >= 'a' && character <= 'z') ||
                (character >= '0' && character <= '9') ||
                character == ' ' || character == '_' || character == '-';
            if (!allowed)
            {
                if (error)
                {
                    *error = "Project name contains an invalid character. Only ASCII letters, digits, "
                        "spaces, underscores, and hyphens are allowed.";
                }
                return false;
            }
        }
        return true;
    }

    bool ProjectFile::ValidateProjectVersion(std::string_view version, std::string* error)
    {
        if (error)
            error->clear();
        if (version.empty())
        {
            if (error)
                *error = "Project version cannot be empty.";
            return false;
        }
        for (const char character : version)
        {
            const bool allowed =
                (character >= 'A' && character <= 'Z') ||
                (character >= 'a' && character <= 'z') ||
                (character >= '0' && character <= '9') ||
                character == '.' || character == '_' || character == '-' || character == '+';
            if (!allowed)
            {
                if (error)
                {
                    *error = "Project version contains an invalid character. Use letters, digits, "
                        "dots, underscores, hyphens, or plus signs.";
                }
                return false;
            }
        }
        return true;
    }

    bool ProjectFile::ValidateSettings(const ProjectSettings& settings, std::string* error)
    {
        if (error)
            error->clear();
        if (!settings.Id.IsValid())
        {
            if (error)
                *error = "Project ID must be a valid non-zero UUID.";
            return false;
        }
        if (!ValidateProjectName(settings.Name, error))
        {
            if (error)
                *error = "Invalid project name: " + *error;
            return false;
        }
        if (!ValidateProjectVersion(settings.Version, error))
        {
            if (error)
                *error = "Invalid project version: " + *error;
            return false;
        }
        if (!settings.EngineVersion.empty() &&
            !ValidateProjectVersion(settings.EngineVersion, error))
        {
            if (error)
                *error = "Invalid project engine version: " + *error;
            return false;
        }
        if (!ValidateRelativeProjectPath(settings.AssetDatabase, "Project asset database path", error))
            return false;
        if (!settings.StartupScene.empty() &&
            !ValidateRelativeProjectPath(settings.StartupScene, "Project startup scene path", error))
        {
            return false;
        }
        const std::pair<const std::filesystem::path*, const char*> resourceDirectories[] = {
            {&settings.MaterialsDirectory, "Project materials directory"},
            {&settings.ShadersDirectory, "Project shaders directory"},
            {&settings.TexturesDirectory, "Project textures directory"},
            {&settings.ModelsDirectory, "Project models directory"},
            {&settings.ScenesDirectory, "Project scenes directory"},
            {&settings.ScriptsDirectory, "Project scripts directory"},
            {&settings.TerrainDirectory, "Project terrain directory"},
            {&settings.BuildDirectory, "Project build directory"}
        };
        for (const auto& [directory, label] : resourceDirectories)
        {
            if (!ValidateProjectResourceDirectory(*directory, label, error))
                return false;
        }
        for (const char character : settings.BuildConfiguration)
        {
            const bool allowed =
                (character >= 'A' && character <= 'Z') ||
                (character >= 'a' && character <= 'z') ||
                (character >= '0' && character <= '9') ||
                character == '_' || character == '-' || character == '.' || character == '+';
            if (!allowed)
            {
                if (error)
                    *error = "Project build configuration contains an invalid character. Use letters, "
                        "digits, dots, underscores, hyphens, or plus signs.";
                return false;
            }
        }
        return true;
    }

    bool ProjectFile::ValidateNewProjectLocation(const std::filesystem::path& location, std::string* error)
    {
        if (error)
            error->clear();
        if (location.empty())
        {
            if (error)
                *error = "Project location cannot be empty.";
            return false;
        }

        std::error_code filesystemError;
        const auto status = std::filesystem::status(location, filesystemError);
        if (filesystemError || !std::filesystem::exists(status))
        {
            if (error)
                *error = "Project location does not exist: " + location.string();
            return false;
        }
        if (!std::filesystem::is_directory(status))
        {
            if (error)
                *error = "Project location is not a directory: " + location.string();
            return false;
        }

        const bool empty = std::filesystem::is_empty(location, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not inspect project location: " + filesystemError.message();
            return false;
        }
        if (!empty)
        {
            if (error)
                *error = "Project location must be an empty directory: " + location.string();
            return false;
        }
        return true;
    }

    std::filesystem::path ProjectFile::DeriveProjectFileName(std::string_view projectName)
    {
        std::string fileName{projectName};
        std::replace(fileName.begin(), fileName.end(), ' ', '-');
        fileName += ".mofai";
        return std::filesystem::path{fileName};
    }

    bool ProjectFile::Load(
        const std::filesystem::path& filePath,
        ProjectFileData& outProject,
        std::string* error)
    {
        if (error)
            error->clear();
        if (filePath.empty() || filePath.filename().empty())
        {
            if (error)
                *error = "Project file path must name a file.";
            return false;
        }
        if (!HasProjectExtension(filePath))
        {
            if (error)
                *error = "Project file must use the .mofai (or legacy .art) extension: " + filePath.string();
            return false;
        }

        std::error_code filesystemError;
        const std::filesystem::path canonicalPath = std::filesystem::canonical(filePath, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not access project file: " + filesystemError.message();
            return false;
        }
        const bool isRegularFile = std::filesystem::is_regular_file(canonicalPath, filesystemError);
        if (filesystemError || !isRegularFile)
        {
            if (error)
                *error = "Project path is not a regular file: " + canonicalPath.string();
            return false;
        }

        std::ifstream file(canonicalPath, std::ios::binary);
        if (!file)
        {
            if (error)
                *error = "Could not open project file: " + canonicalPath.string();
            return false;
        }

        std::string line;
        if (!std::getline(file, line))
        {
            if (error)
                *error = "Project file is empty: " + canonicalPath.string();
            return false;
        }
        StripCarriageReturn(line);
        if (line != ProjectHeader && line != LegacyProjectHeader)
        {
            if (error)
            {
                if (line.starts_with(ProjectHeaderPrefix) || line.starts_with(LegacyProjectHeaderPrefix))
                    *error = "Unsupported project file version: " + line;
                else
                    *error = "Invalid project file header: expected '" + std::string{ProjectHeader} +
                        "' or legacy '" + std::string{LegacyProjectHeader} + "'.";
            }
            return false;
        }

        AssetId id;
        std::string name;
        std::string version;
        std::string engineVersion;
        std::filesystem::path assetDatabase;
        std::filesystem::path startupScene;
        std::filesystem::path materialsDirectory;
        std::filesystem::path shadersDirectory;
        std::filesystem::path texturesDirectory;
        std::filesystem::path modelsDirectory;
        std::filesystem::path scenesDirectory;
        std::filesystem::path scriptsDirectory;
        std::filesystem::path terrainDirectory;
        std::filesystem::path buildDirectory;
        std::string buildConfiguration;
        bool seenId = false;
        bool seenName = false;
        bool seenVersion = false;
        bool seenEngineVersion = false;
        bool seenRoot = false;
        bool seenAssetDatabase = false;
        bool seenStartupScene = false;
        bool seenMaterialsDirectory = false;
        bool seenShadersDirectory = false;
        bool seenTexturesDirectory = false;
        bool seenModelsDirectory = false;
        bool seenScenesDirectory = false;
        bool seenScriptsDirectory = false;
        bool seenTerrainDirectory = false;
        bool seenBuildDirectory = false;
        bool seenBuildConfiguration = false;

        std::size_t lineNumber = 1;
        while (std::getline(file, line))
        {
            ++lineNumber;
            StripCarriageReturn(line);
            if (line.empty())
            {
                if (error)
                    *error = "Malformed empty line in project file at line " + std::to_string(lineNumber) + ".";
                return false;
            }

            const std::size_t separator = line.find('=');
            if (separator == std::string::npos)
            {
                if (error)
                {
                    *error = "Malformed project file line " + std::to_string(lineNumber) +
                        ": expected 'key = value'.";
                }
                return false;
            }

            const std::string key = Trim(std::string_view{line}.substr(0, separator));
            const std::string value = Trim(std::string_view{line}.substr(separator + 1));
            if (key.empty())
            {
                if (error)
                    *error = "Malformed project file line " + std::to_string(lineNumber) + ": missing key.";
                return false;
            }

            auto markSeen = [&](bool& seen, const char* keyName) -> bool {
                if (seen)
                {
                    if (error)
                    {
                        *error = "Duplicate project file key '" + std::string{keyName} +
                            "' at line " + std::to_string(lineNumber) + ".";
                    }
                    return false;
                }
                seen = true;
                return true;
            };

            if (key == "id")
            {
                if (!markSeen(seenId, "id"))
                    return false;
                const auto parsed = AssetId::Parse(value);
                if (!parsed)
                {
                    if (error)
                    {
                        *error = "Invalid project ID on line " + std::to_string(lineNumber) +
                            ": expected a UUID.";
                    }
                    return false;
                }
                id = *parsed;
            }
            else if (key == "name")
            {
                if (!markSeen(seenName, "name"))
                    return false;
                name = value;
            }
            else if (key == "version")
            {
                if (!markSeen(seenVersion, "version"))
                    return false;
                version = value;
            }
            else if (key == "engine_version")
            {
                if (!markSeen(seenEngineVersion, "engine_version"))
                    return false;
                engineVersion = value;
            }
            else if (key == "root")
            {
                if (!markSeen(seenRoot, "root"))
                    return false;
                if (value != ".")
                {
                    if (error)
                    {
                        *error = "Project file root must be '.', but line " + std::to_string(lineNumber) +
                            " specifies '" + value + "'.";
                    }
                    return false;
                }
            }
            else if (key == "asset_database")
            {
                if (!markSeen(seenAssetDatabase, "asset_database"))
                    return false;
                assetDatabase = value;
            }
            else if (key == "startup_scene")
            {
                if (!markSeen(seenStartupScene, "startup_scene"))
                    return false;
                startupScene = value;
            }
            else if (key == "materials_directory")
            {
                if (!markSeen(seenMaterialsDirectory, "materials_directory"))
                    return false;
                materialsDirectory = value;
            }
            else if (key == "shaders_directory")
            {
                if (!markSeen(seenShadersDirectory, "shaders_directory"))
                    return false;
                shadersDirectory = value;
            }
            else if (key == "textures_directory")
            {
                if (!markSeen(seenTexturesDirectory, "textures_directory"))
                    return false;
                texturesDirectory = value;
            }
            else if (key == "models_directory")
            {
                if (!markSeen(seenModelsDirectory, "models_directory"))
                    return false;
                modelsDirectory = value;
            }
            else if (key == "scenes_directory")
            {
                if (!markSeen(seenScenesDirectory, "scenes_directory"))
                    return false;
                scenesDirectory = value;
            }
            else if (key == "scripts_directory")
            {
                if (!markSeen(seenScriptsDirectory, "scripts_directory"))
                    return false;
                scriptsDirectory = value;
            }
            else if (key == "terrain_directory")
            {
                if (!markSeen(seenTerrainDirectory, "terrain_directory"))
                    return false;
                terrainDirectory = value;
            }
            else if (key == "build_directory")
            {
                if (!markSeen(seenBuildDirectory, "build_directory"))
                    return false;
                buildDirectory = value;
            }
            else if (key == "cmake_root")
            {
                // Obsolete external CMake root setting: ignore safely so legacy .mofai files still open.
                continue;
            }
            else if (key == "build_configuration")
            {
                if (!markSeen(seenBuildConfiguration, "build_configuration"))
                    return false;
                buildConfiguration = value;
            }
            else
            {
                if (error)
                    *error = "Unknown project file key '" + key + "' at line " + std::to_string(lineNumber) + ".";
                return false;
            }
        }
        if (!file.eof() && file.fail())
        {
            if (error)
                *error = "Failed while reading project file: " + canonicalPath.string();
            return false;
        }

        const std::pair<const char*, bool> requiredKeys[] = {
            {"id", seenId},
            {"name", seenName},
            {"version", seenVersion},
            {"root", seenRoot},
            {"asset_database", seenAssetDatabase},
            {"startup_scene", seenStartupScene}
        };
        for (const auto& [keyName, seen] : requiredKeys)
        {
            if (!seen)
            {
                if (error)
                    *error = "Project file is missing required key '" + std::string{keyName} + "'.";
                return false;
            }
        }

        auto normalizeOptional = [](const std::filesystem::path& path) {
            return path.empty() ? std::filesystem::path{} : path.lexically_normal();
        };
        ProjectSettings settings{
            .Id = id,
            .Name = std::move(name),
            .Version = std::move(version),
            .EngineVersion = std::move(engineVersion),
            .StartupScene = normalizeOptional(startupScene),
            .AssetDatabase = assetDatabase.lexically_normal(),
            .MaterialsDirectory = normalizeOptional(materialsDirectory),
            .ShadersDirectory = normalizeOptional(shadersDirectory),
            .TexturesDirectory = normalizeOptional(texturesDirectory),
            .ModelsDirectory = normalizeOptional(modelsDirectory),
            .ScenesDirectory = normalizeOptional(scenesDirectory),
            .ScriptsDirectory = normalizeOptional(scriptsDirectory),
            .TerrainDirectory = normalizeOptional(terrainDirectory),
            .BuildDirectory = normalizeOptional(buildDirectory),
            .BuildConfiguration = std::move(buildConfiguration)
        };
        if (!ValidateSettings(settings, error))
        {
            if (error)
                *error = "Invalid project file: " + *error;
            return false;
        }

        outProject.Settings = std::move(settings);
        outProject.FilePath = canonicalPath;
        outProject.Root = canonicalPath.parent_path();
        return true;
    }

    bool ProjectFile::Save(
        const std::filesystem::path& filePath,
        const ProjectSettings& settings,
        std::string* error)
    {
        if (error)
            error->clear();
        if (filePath.empty() || filePath.filename().empty())
        {
            if (error)
                *error = "Project file path must name a file.";
            return false;
        }
        if (!HasProjectExtension(filePath))
        {
            if (error)
                *error = "Project file must use the .mofai (or legacy .art) extension: " + filePath.string();
            return false;
        }
        if (!ValidateSettings(settings, error))
            return false;

        const std::string_view header = IsLegacyProjectExtension(filePath)
            ? LegacyProjectHeader
            : ProjectHeader;

        std::filesystem::path temporaryPath = filePath;
        temporaryPath += ".tmp";
        {
            std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                if (error)
                    *error = "Could not open temporary project file for writing: " + temporaryPath.string();
                return false;
            }
            stream << header << '\n';
            stream << "id = " << settings.Id.ToString() << '\n';
            stream << "name = " << settings.Name << '\n';
            stream << "version = " << settings.Version << '\n';
            if (!settings.EngineVersion.empty())
                stream << "engine_version = " << settings.EngineVersion << '\n';
            stream << "root = .\n";
            stream << "asset_database = " << settings.AssetDatabase.lexically_normal().generic_string() << '\n';
            stream << "startup_scene = ";
            if (!settings.StartupScene.empty())
                stream << settings.StartupScene.lexically_normal().generic_string();
            stream << '\n';
            const std::pair<const char*, const std::filesystem::path*> optionalPaths[] = {
                {"materials_directory", &settings.MaterialsDirectory},
                {"shaders_directory", &settings.ShadersDirectory},
                {"textures_directory", &settings.TexturesDirectory},
                {"models_directory", &settings.ModelsDirectory},
                {"scenes_directory", &settings.ScenesDirectory},
                {"scripts_directory", &settings.ScriptsDirectory},
                {"terrain_directory", &settings.TerrainDirectory},
                {"build_directory", &settings.BuildDirectory}
            };
            for (const auto& [key, path] : optionalPaths)
            {
                if (!path->empty())
                    stream << key << " = " << path->lexically_normal().generic_string() << '\n';
            }
            if (!settings.BuildConfiguration.empty())
                stream << "build_configuration = " << settings.BuildConfiguration << '\n';
            stream.flush();
            if (!stream.good())
            {
                stream.close();
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Failed while writing the temporary project file.";
                return false;
            }
        }

        std::error_code existsError;
        const bool targetExists = std::filesystem::exists(filePath, existsError);
        if (existsError)
        {
            std::error_code removeError;
            std::filesystem::remove(temporaryPath, removeError);
            if (error)
                *error = "Could not inspect the existing project file: " + existsError.message();
            return false;
        }
        if (targetExists)
        {
            std::filesystem::path backupPath = filePath;
            backupPath += ".bak";
            std::error_code backupError;
            std::filesystem::copy_file(
                filePath, backupPath, std::filesystem::copy_options::overwrite_existing, backupError);
            if (backupError)
            {
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Could not back up the existing project file: " + backupError.message();
                return false;
            }
        }

#ifdef _WIN32
        if (targetExists)
        {
            std::error_code removeTargetError;
            std::filesystem::remove(filePath, removeTargetError);
            if (removeTargetError)
            {
                std::error_code removeError;
                std::filesystem::remove(temporaryPath, removeError);
                if (error)
                    *error = "Could not replace the project file: " + removeTargetError.message();
                return false;
            }
        }
#endif
        std::error_code replaceError;
        std::filesystem::rename(temporaryPath, filePath, replaceError);
        if (replaceError)
        {
            std::error_code removeError;
            std::filesystem::remove(temporaryPath, removeError);
            if (error)
                *error = "Could not replace the project file: " + replaceError.message();
            return false;
        }
        return true;
    }
}
