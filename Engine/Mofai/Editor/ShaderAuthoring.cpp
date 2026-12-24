#include "ShaderAuthoring.h"

#include "PrimitiveAssets.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

namespace Mofai::Editor
{
    namespace
    {
        std::string Lowercase(std::string value)
        {
            std::transform(value.begin(), value.end(), value.begin(),
                [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
            return value;
        }

        bool WriteTextFile(const std::filesystem::path& path, std::string_view contents, std::string* error)
        {
            std::error_code filesystemError;
            if (!path.parent_path().empty())
            {
                std::filesystem::create_directories(path.parent_path(), filesystemError);
                if (filesystemError)
                {
                    if (error)
                        *error = "Could not create directory " + path.parent_path().string() + ": " +
                            filesystemError.message();
                    return false;
                }
            }
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            if (!output)
            {
                if (error)
                    *error = "Could not write shader file " + path.string();
                return false;
            }
            output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            output.flush();
            if (!output.good())
            {
                if (error)
                    *error = "Failed while writing shader file " + path.string();
                return false;
            }
            return true;
        }
    }

    std::filesystem::path NormalizeShaderPairBasePath(std::string_view value)
    {
        std::string trimmed;
        const auto first = value.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos)
            return {};
        const auto last = value.find_last_not_of(" \t\r\n");
        trimmed.assign(value.substr(first, last - first + 1));
        std::replace(trimmed.begin(), trimmed.end(), '\\', '/');
        while (trimmed.starts_with("./"))
            trimmed.erase(0, 2);
        while (!trimmed.empty() && trimmed.front() == '/')
            trimmed.erase(trimmed.begin());
        if (trimmed.empty())
            return {};
        std::filesystem::path path{trimmed};
        const std::string extension = Lowercase(path.extension().string());
        if (extension == ".vert" || extension == ".frag")
            path.replace_extension();
        else if (!extension.empty())
            return {};
        if (path.empty() || path.filename().empty())
            return {};
        std::string error;
        if (!ValidateAssetRelativePath(path, &error))
            return {};
        return path.lexically_normal();
    }

    bool CreateShaderPairAsset(
        AssetRegistry& registry,
        const ProjectResourceLocations& locations,
        std::string_view relativeBasePath,
        AssetId& outVertex,
        AssetId& outFragment,
        std::string* error)
    {
        outVertex = {};
        outFragment = {};
        if (error)
            error->clear();
        if (!registry.IsInitialized())
        {
            if (error)
                *error = "Asset registry is not initialized with a project root.";
            return false;
        }
        std::filesystem::path base;
        if (relativeBasePath.empty())
            base = (locations.Shaders / "NewShader").lexically_normal();
        else
            base = NormalizeShaderPairBasePath(relativeBasePath);
        if (base.empty())
        {
            if (error)
                *error = "Enter a project-relative shader path without an extension (for example shaders/MyShader).";
            return false;
        }

        const std::filesystem::path root = registry.GetRoot();
        const std::filesystem::path vertexRelative =
            (base.parent_path() / (base.filename().string() + ".vert")).lexically_normal();
        const std::filesystem::path fragmentRelative =
            (base.parent_path() / (base.filename().string() + ".frag")).lexically_normal();
        std::error_code filesystemError;
        const std::filesystem::path vertexAbsolute = root / vertexRelative;
        const std::filesystem::path fragmentAbsolute = root / fragmentRelative;
        if (std::filesystem::exists(vertexAbsolute, filesystemError) ||
            std::filesystem::exists(fragmentAbsolute, filesystemError))
        {
            if (error)
                *error = "A shader file already exists at " + vertexRelative.generic_string() +
                    " or " + fragmentRelative.generic_string() + ".";
            return false;
        }
        if (!WriteTextFile(vertexAbsolute, GetDefaultLitVertexShaderSource(), error))
            return false;
        if (!WriteTextFile(fragmentAbsolute, GetDefaultLitFragmentShaderSource(), error))
        {
            std::error_code removeError;
            std::filesystem::remove(vertexAbsolute, removeError);
            return false;
        }

        std::string message;
        if (!registry.Scan(&message) || !registry.Save(&message))
        {
            if (error)
                *error = "Could not register shader files: " + message;
            return false;
        }
        const AssetRecord* vertexRecord = registry.FindByPath(vertexRelative);
        const AssetRecord* fragmentRecord = registry.FindByPath(fragmentRelative);
        if (!vertexRecord || vertexRecord->Type != AssetType::Shader ||
            !fragmentRecord || fragmentRecord->Type != AssetType::Shader)
        {
            if (error)
                *error = "Created shader files are not registered as shader assets.";
            return false;
        }
        outVertex = vertexRecord->Id;
        outFragment = fragmentRecord->Id;
        return true;
    }
}
