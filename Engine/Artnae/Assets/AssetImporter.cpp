#include "AssetImporter.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace Artnae
{
    namespace
    {
        std::string Trim(std::string_view value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return std::string{value.substr(first, last - first + 1)};
        }

        bool ParseTint(std::string_view value)
        {
            std::string components{value};
            std::replace(components.begin(), components.end(), ',', ' ');
            std::istringstream values(components);
            float red = 0.0f;
            float green = 0.0f;
            float blue = 0.0f;
            float alpha = 0.0f;
            std::string trailing;
            return static_cast<bool>(values >> red >> green >> blue >> alpha) &&
                !(values >> trailing) &&
                std::isfinite(red) && std::isfinite(green) &&
                std::isfinite(blue) && std::isfinite(alpha);
        }

        bool ResolveDependencyPath(
            const std::filesystem::path& materialRelativePath,
            const std::string& value,
            std::size_t lineNumber,
            std::filesystem::path& outPath,
            std::string* error)
        {
            std::filesystem::path candidate{value};
            if (candidate.is_relative())
                candidate = (materialRelativePath.parent_path() / candidate).lexically_normal();
            else
                candidate = candidate.lexically_normal();

            if (!ValidateAssetRelativePath(candidate, error))
            {
                if (error)
                    *error = "Invalid dependency path in material " +
                        materialRelativePath.generic_string() + ":" + std::to_string(lineNumber) +
                        ": " + *error;
                return false;
            }
            outPath = candidate.lexically_normal();
            return true;
        }

        void AddUniqueDependency(
            std::vector<std::filesystem::path>& dependencies,
            const std::filesystem::path& path)
        {
            for (const auto& existing : dependencies)
            {
                if (existing.generic_string() == path.generic_string())
                    return;
            }
            dependencies.push_back(path);
        }

        bool ImportMaterial(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& relativePath,
            AssetImportResult& result,
            std::string* error)
        {
            const std::filesystem::path filePath = projectRoot / relativePath;
            std::ifstream file(filePath);
            if (!file)
            {
                if (error)
                    *error = "Could not open material file: " + filePath.string();
                return false;
            }

            bool hasVertex = false;
            bool hasFragment = false;
            bool hasTexture = false;
            bool hasTint = false;
            std::filesystem::path vertexPath;
            std::filesystem::path fragmentPath;
            std::filesystem::path texturePath;

            std::string line;
            std::size_t lineNumber = 0;
            while (std::getline(file, line))
            {
                ++lineNumber;
                const std::string trimmed = Trim(line);
                if (trimmed.empty() || trimmed.starts_with('#'))
                    continue;

                const std::size_t separator = trimmed.find('=');
                if (separator == std::string::npos)
                {
                    if (error)
                        *error = "Expected key=value in " + relativePath.generic_string() + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
                const std::string key = Trim(std::string_view{trimmed}.substr(0, separator));
                const std::string value = Trim(std::string_view{trimmed}.substr(separator + 1));
                if (value.empty())
                {
                    if (error)
                        *error = "Empty material value in " + relativePath.generic_string() + ":" +
                            std::to_string(lineNumber);
                    return false;
                }

                bool* seen = nullptr;
                if (key == "vertex")
                {
                    seen = &hasVertex;
                    if (!ResolveDependencyPath(relativePath, value, lineNumber, vertexPath, error))
                        return false;
                }
                else if (key == "fragment")
                {
                    seen = &hasFragment;
                    if (!ResolveDependencyPath(relativePath, value, lineNumber, fragmentPath, error))
                        return false;
                }
                else if (key == "texture")
                {
                    seen = &hasTexture;
                    if (!ResolveDependencyPath(relativePath, value, lineNumber, texturePath, error))
                        return false;
                }
                else if (key == "tint")
                {
                    seen = &hasTint;
                    if (!ParseTint(value))
                    {
                        if (error)
                            *error = "Tint must contain four finite numbers in " +
                                relativePath.generic_string() + ":" + std::to_string(lineNumber);
                        return false;
                    }
                }
                else
                {
                    if (error)
                        *error = "Unknown material property '" + key + "' in " +
                            relativePath.generic_string() + ":" + std::to_string(lineNumber);
                    return false;
                }

                if (*seen)
                {
                    if (error)
                        *error = "Duplicate material property '" + key + "' in " +
                            relativePath.generic_string();
                    return false;
                }
                *seen = true;
            }

            if (!file.eof() && file.fail())
            {
                if (error)
                    *error = "Failed while reading material file: " + relativePath.generic_string();
                return false;
            }
            if (!hasVertex || !hasFragment)
            {
                if (error)
                    *error = "Material file must specify vertex and fragment shader paths: " +
                        relativePath.generic_string();
                return false;
            }

            AddUniqueDependency(result.Dependencies, vertexPath);
            AddUniqueDependency(result.Dependencies, fragmentPath);
            if (hasTexture)
                AddUniqueDependency(result.Dependencies, texturePath);
            return true;
        }
    }

    bool AssetImporter::Import(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& relativePath,
        AssetType type,
        AssetImportResult& result,
        std::string* error) const
    {
        if (error)
            error->clear();
        result = {};
        if (!ValidateAssetRelativePath(relativePath, error))
            return false;
        if (type != AssetType::Material)
            return true;
        return ImportMaterial(projectRoot, relativePath, result, error);
    }
}
