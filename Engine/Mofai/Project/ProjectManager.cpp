#include "ProjectManager.h"

#include "ProjectFile.h"
#include "ProjectLayout.h"
#include "ProjectTemplate.h"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <utility>
#include <vector>

namespace Mofai
{
    namespace
    {
        void AssignError(std::string* error, std::string message)
        {
            if (error)
                *error = std::move(message);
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

        bool HasProjectExtension(const std::filesystem::path& path)
        {
            const std::string extension = path.extension().string();
            return EqualsIgnoreCase(extension, ".mofai") || EqualsIgnoreCase(extension, ".art");
        }

        bool ValidateExistingDirectory(
            const std::filesystem::path& folder,
            std::filesystem::path& outCanonical,
            std::string* error)
        {
            if (folder.empty())
            {
                AssignError(error, "Project folder cannot be empty.");
                return false;
            }
            std::error_code filesystemError;
            const auto canonical = std::filesystem::canonical(folder, filesystemError);
            if (filesystemError)
            {
                AssignError(error, "Project folder does not exist or is inaccessible: " + folder.string());
                return false;
            }
            const bool isDirectory = std::filesystem::is_directory(canonical, filesystemError);
            if (filesystemError || !isDirectory)
            {
                AssignError(error, "Project folder is not a directory: " + folder.string());
                return false;
            }
            outCanonical = canonical;
            return true;
        }

        bool FindProjectFiles(
            const std::filesystem::path& folder,
            std::vector<std::filesystem::path>& outFiles,
            std::string* error)
        {
            outFiles.clear();
            std::error_code filesystemError;
            std::filesystem::directory_iterator iterator(folder, filesystemError);
            if (filesystemError)
            {
                AssignError(error, "Could not inspect project folder: " + filesystemError.message());
                return false;
            }
            const std::filesystem::directory_iterator end;
            for (; iterator != end; iterator.increment(filesystemError))
            {
                if (filesystemError)
                {
                    AssignError(error, "Could not continue inspecting project folder: " +
                        filesystemError.message());
                    return false;
                }
                const auto& entry = *iterator;
                const bool isRegularFile = entry.is_regular_file(filesystemError);
                if (filesystemError)
                {
                    AssignError(error, "Could not inspect folder entry: " + filesystemError.message());
                    return false;
                }
                if (isRegularFile && HasProjectExtension(entry.path()))
                    outFiles.push_back(entry.path());
            }
            if (filesystemError)
            {
                AssignError(error, "Could not finish inspecting project folder: " + filesystemError.message());
                return false;
            }
            std::sort(outFiles.begin(), outFiles.end(), [](const auto& left, const auto& right) {
                return left.generic_string() < right.generic_string();
            });
            return true;
        }

        std::string DeriveNameFromFolder(const std::filesystem::path& canonicalFolder)
        {
            std::string name = canonicalFolder.filename().string();
            for (char& character : name)
            {
                const bool allowed =
                    (character >= 'A' && character <= 'Z') ||
                    (character >= 'a' && character <= 'z') ||
                    (character >= '0' && character <= '9') ||
                    character == ' ' || character == '_' || character == '-';
                if (!allowed)
                    character = '-';
            }
            if (name.empty())
                name = "Project";
            return name;
        }

        bool CreateDirectoryChecked(const std::filesystem::path& path, std::string* error)
        {
            std::error_code filesystemError;
            std::filesystem::create_directories(path, filesystemError);
            if (filesystemError)
            {
                AssignError(error, "Could not create directory " + path.string() + ": " +
                    filesystemError.message());
                return false;
            }
            const bool isDirectory = std::filesystem::is_directory(path, filesystemError);
            if (filesystemError || !isDirectory)
            {
                AssignError(error, "Path is not an accessible directory: " + path.string());
                return false;
            }
            return true;
        }
    }

    bool ProjectManager::CreateProject(
        const std::filesystem::path& location,
        std::string_view projectName,
        std::string* error)
    {
        return CreateProject(location, projectName, ProjectCreationOptions{}, error);
    }

    bool ProjectManager::CreateProject(
        const std::filesystem::path& location,
        std::string_view projectName,
        const ProjectCreationOptions& options,
        std::string* error)
    {
        if (error)
            error->clear();

        std::string message;
        if (!ProjectFile::ValidateProjectName(projectName, &message))
        {
            AssignError(error, message);
            return false;
        }
        if (!ProjectFile::ValidateNewProjectLocation(location, &message))
        {
            AssignError(error, message);
            return false;
        }

        std::error_code filesystemError;
        const auto canonicalRoot = std::filesystem::canonical(location, filesystemError);
        if (filesystemError)
        {
            AssignError(error, "Could not resolve project location: " + filesystemError.message());
            return false;
        }

        const std::filesystem::path projectFilePath =
            canonicalRoot / ProjectFile::DeriveProjectFileName(projectName);
        const bool projectFileExists = std::filesystem::exists(projectFilePath, filesystemError);
        if (filesystemError || projectFileExists)
        {
            AssignError(error, "A project file already exists at: " + projectFilePath.string());
            return false;
        }

        // Only project metadata is mandatory. Resource locations are persisted for later use and
        // their directories are created on demand only when assets are actually written.
        std::filesystem::path storedCMakeRoot;
        if (!options.CMakeRoot.empty())
        {
            if (options.GenerateCppCMakeProject)
            {
                AssignError(error,
                    "Choose either Generate C++ CMake project or an existing CMake root file, not both.");
                return false;
            }
            if (!ResolveProjectCMakeRootSelection(canonicalRoot, options.CMakeRoot, storedCMakeRoot, &message))
            {
                AssignError(error, message);
                return false;
            }
        }
        const std::filesystem::path metadataDirectory = canonicalRoot / ".mofai";
        ProjectSettings settings{
            .Id = AssetId::Generate(),
            .Name = std::string{projectName},
            .Version = "0.1.0",
            .StartupScene = {},
            .AssetDatabase = ".mofai/assets.artdb",
            .MaterialsDirectory = options.MaterialsDirectory,
            .ShadersDirectory = options.ShadersDirectory,
            .TexturesDirectory = options.TexturesDirectory,
            .ModelsDirectory = options.ModelsDirectory,
            .ScenesDirectory = options.ScenesDirectory,
            .ScriptsDirectory = options.ScriptsDirectory,
            .TerrainDirectory = options.TerrainDirectory,
            .BuildDirectory = options.BuildDirectory,
            .CMakeRoot = storedCMakeRoot,
            .BuildConfiguration = options.BuildConfiguration
        };
        if (!ProjectFile::ValidateSettings(settings, &message))
        {
            AssignError(error, message);
            return false;
        }

        std::filesystem::path templateSourceDirectory;
        auto rollback = [&]() {
            std::error_code removeError;
            std::filesystem::remove(projectFilePath, removeError);
            std::filesystem::remove(std::filesystem::path{projectFilePath.string() + ".bak"}, removeError);
            std::filesystem::remove(canonicalRoot / "CMakeLists.txt", removeError);
            if (!templateSourceDirectory.empty() &&
                templateSourceDirectory != canonicalRoot &&
                templateSourceDirectory.lexically_relative(canonicalRoot).string().find("..") != 0)
            {
                std::filesystem::remove_all(templateSourceDirectory, removeError);
            }
            std::filesystem::remove_all(metadataDirectory, removeError);
        };

        if (!CreateDirectoryChecked(metadataDirectory, &message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        if (!ProjectFile::Save(projectFilePath, settings, &message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        if (options.GenerateCppCMakeProject)
        {
            const ProjectResourceLocations locations = ResolveProjectLocations(settings, canonicalRoot);
            templateSourceDirectory = (canonicalRoot / locations.Scripts).lexically_normal();
            GeneratedProjectTemplate generatedTemplate;
            if (!GenerateCppProjectTemplate(
                    canonicalRoot, settings, DiscoverEngineSourceDirectory(), &generatedTemplate, &message))
            {
                rollback();
                AssignError(error, message);
                return false;
            }
            templateSourceDirectory = generatedTemplate.MainSource.parent_path();
        }

        AssetRegistry registry;
        if (!registry.Initialize(canonicalRoot, settings.AssetDatabase, &message) ||
            !registry.Scan(&message) ||
            !registry.Save(&message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        Project candidate;
        candidate.m_Settings = std::move(settings);
        candidate.m_ProjectFilePath = projectFilePath;
        candidate.m_Root = canonicalRoot;
        candidate.m_Registry = std::move(registry);
        candidate.m_Warnings.clear();
        m_ActiveProject = std::move(candidate);
        return true;
    }

    bool ProjectManager::OpenProject(
        const std::filesystem::path& projectFile,
        std::string* error)
    {
        return OpenProject(projectFile, std::filesystem::path{}, error);
    }

    bool ProjectManager::OpenProject(
        const std::filesystem::path& projectFile,
        const std::filesystem::path& cmakeRootFile,
        std::string* error)
    {
        if (error)
            error->clear();

        ProjectFileData fileData;
        std::string message;
        if (!ProjectFile::Load(projectFile, fileData, &message))
        {
            AssignError(error, message);
            return false;
        }

        bool settingsChanged = false;
        if (!cmakeRootFile.empty())
        {
            std::filesystem::path storedCMakeRoot;
            if (!ResolveProjectCMakeRootSelection(fileData.Root, cmakeRootFile, storedCMakeRoot, &message))
            {
                AssignError(error, message);
                return false;
            }
            if (fileData.Settings.CMakeRoot != storedCMakeRoot)
            {
                fileData.Settings.CMakeRoot = storedCMakeRoot;
                settingsChanged = true;
            }
        }

        AssetRegistry registry;
        AssetRegistryLoadStatus loadStatus = AssetRegistryLoadStatus::Error;
        std::vector<std::string> projectWarnings;
        if (!registry.Load(fileData.Root, fileData.Settings.AssetDatabase, &message, &loadStatus))
        {
            if (loadStatus != AssetRegistryLoadStatus::CorruptDatabase)
            {
                AssignError(error, message);
                return false;
            }

            projectWarnings.push_back(
                "Asset database was corrupt and has been rebuilt from a scan; asset GUIDs may change. " +
                message);
            std::string rebuildError;
            if (!registry.Initialize(fileData.Root, fileData.Settings.AssetDatabase, &rebuildError))
            {
                AssignError(error, "Failed to rebuild corrupt asset database: " + rebuildError);
                return false;
            }
            if (!registry.Scan(&rebuildError))
            {
                AssignError(error, "Failed to rescan project after database corruption: " + rebuildError);
                return false;
            }
            if (!registry.Save(&rebuildError))
            {
                AssignError(error, "Failed to save rebuilt asset database: " + rebuildError);
                return false;
            }
        }
        else
        {
            if (!registry.Scan(&message))
            {
                AssignError(error, message);
                return false;
            }
            if (registry.IsDirty())
            {
                if (!registry.Save(&message))
                {
                    AssignError(error, message);
                    return false;
                }
            }
        }

        if (settingsChanged &&
            !ProjectFile::Save(fileData.FilePath, fileData.Settings, &message))
        {
            AssignError(error, message);
            return false;
        }

        Project candidate;
        candidate.m_Settings = fileData.Settings;
        candidate.m_ProjectFilePath = fileData.FilePath;
        candidate.m_Root = fileData.Root;
        candidate.m_Registry = std::move(registry);
        candidate.m_Warnings = std::move(projectWarnings);
        m_ActiveProject = std::move(candidate);
        return true;
    }

    bool ProjectManager::ImportFolder(
        const std::filesystem::path& folder,
        std::string_view projectName,
        std::string* error)
    {
        return ImportFolder(folder, projectName, std::filesystem::path{}, error);
    }

    bool ProjectManager::ImportFolder(
        const std::filesystem::path& folder,
        std::string_view projectName,
        const std::filesystem::path& cmakeRootFile,
        std::string* error)
    {
        if (error)
            error->clear();

        std::filesystem::path canonicalRoot;
        std::string message;
        if (!ValidateExistingDirectory(folder, canonicalRoot, &message))
        {
            AssignError(error, message);
            return false;
        }

        std::vector<std::filesystem::path> projectFiles;
        if (!FindProjectFiles(canonicalRoot, projectFiles, &message))
        {
            AssignError(error, message);
            return false;
        }
        if (projectFiles.size() > 1)
        {
            AssignError(error, "Folder contains multiple .mofai or legacy .art project files: " + canonicalRoot.string());
            return false;
        }
        if (projectFiles.size() == 1)
            return OpenProject(projectFiles.front(), cmakeRootFile, error);

        std::filesystem::path storedCMakeRoot;
        if (!cmakeRootFile.empty() &&
            !ResolveProjectCMakeRootSelection(canonicalRoot, cmakeRootFile, storedCMakeRoot, &message))
        {
            AssignError(error, message);
            return false;
        }

        std::string resolvedName;
        if (!projectName.empty())
        {
            if (!ProjectFile::ValidateProjectName(projectName, &message))
            {
                AssignError(error, message);
                return false;
            }
            resolvedName = std::string{projectName};
        }
        else
        {
            resolvedName = DeriveNameFromFolder(canonicalRoot);
            if (!ProjectFile::ValidateProjectName(resolvedName, &message))
            {
                AssignError(error, message);
                return false;
            }
        }

        const std::filesystem::path projectFilePath =
            canonicalRoot / ProjectFile::DeriveProjectFileName(resolvedName);
        std::error_code filesystemError;
        const bool projectFileExists = std::filesystem::exists(projectFilePath, filesystemError);
        if (filesystemError || projectFileExists)
        {
            AssignError(error, "A project file already exists at: " + projectFilePath.string());
            return false;
        }

        const std::filesystem::path metadataDirectory = canonicalRoot / ".mofai";
        const std::filesystem::path databasePath = metadataDirectory / "assets.artdb";
        const bool metadataExisted = std::filesystem::exists(metadataDirectory, filesystemError);
        if (filesystemError)
        {
            AssignError(error, "Could not inspect .mofai directory: " + filesystemError.message());
            return false;
        }
        filesystemError.clear();
        const bool databaseExisted = std::filesystem::exists(databasePath, filesystemError);
        if (filesystemError)
        {
            AssignError(error, "Could not inspect asset database path: " + filesystemError.message());
            return false;
        }

        auto rollback = [&]() {
            std::error_code removeError;
            std::filesystem::remove(projectFilePath, removeError);
            if (!metadataExisted)
                std::filesystem::remove_all(metadataDirectory, removeError);
            else if (!databaseExisted)
                std::filesystem::remove(databasePath, removeError);
        };

        if (!CreateDirectoryChecked(metadataDirectory, &message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        ProjectSettings settings{
            .Id = AssetId::Generate(),
            .Name = resolvedName,
            .Version = "0.1.0",
            .StartupScene = {},
            .AssetDatabase = ".mofai/assets.artdb",
            .CMakeRoot = storedCMakeRoot
        };
        if (!ProjectFile::Save(projectFilePath, settings, &message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        AssetRegistry registry;
        if (!registry.Initialize(canonicalRoot, settings.AssetDatabase, &message) ||
            !registry.Scan(&message) ||
            !registry.Save(&message))
        {
            rollback();
            AssignError(error, message);
            return false;
        }

        Project candidate;
        candidate.m_Settings = std::move(settings);
        candidate.m_ProjectFilePath = projectFilePath;
        candidate.m_Root = canonicalRoot;
        candidate.m_Registry = std::move(registry);
        candidate.m_Warnings.clear();
        m_ActiveProject = std::move(candidate);
        return true;
    }

    bool ProjectManager::ImportFolder(const std::filesystem::path& folder, std::string* error)
    {
        return ImportFolder(folder, std::string_view{}, error);
    }

    bool ProjectManager::UpdateProjectSettings(
        const ProjectSettings& settings,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!m_ActiveProject)
        {
            AssignError(error, "No active project to update.");
            return false;
        }
        ProjectSettings normalized = settings;
        if (settings.CMakeRoot != m_ActiveProject->m_Settings.CMakeRoot)
        {
            if (settings.CMakeRoot.empty())
            {
                normalized.CMakeRoot.clear();
            }
            else
            {
                std::string message;
                if (!ResolveProjectCMakeRootSelection(
                        m_ActiveProject->m_Root, settings.CMakeRoot, normalized.CMakeRoot, &message))
                {
                    AssignError(error, message);
                    return false;
                }
            }
        }
        if (!ProjectFile::Save(m_ActiveProject->m_ProjectFilePath, normalized, error))
            return false;
        m_ActiveProject->m_Settings = std::move(normalized);
        return true;
    }
}
