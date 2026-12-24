#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace Mofai
{
    struct MaterialColor4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        [[nodiscard]] float& operator[](std::size_t index) noexcept
        {
            switch (index)
            {
                case 0: return x;
                case 1: return y;
                case 2: return z;
                default: return w;
            }
        }
        [[nodiscard]] float operator[](std::size_t index) const noexcept
        {
            switch (index)
            {
                case 0: return x;
                case 1: return y;
                case 2: return z;
                default: return w;
            }
        }
    };

    // Parsed .artmat description. Paths are stored exactly as written in the file (relative to the
    // material unless absolute) so callers can resolve them against their own project/asset root.
    struct MaterialFileData
    {
        std::filesystem::path VertexShader;
        std::filesystem::path FragmentShader;
        std::filesystem::path Texture;
        std::filesystem::path NormalMap;
        MaterialColor4 Tint{1.0f, 1.0f, 1.0f, 1.0f};
        MaterialColor4 Emissive{0.0f, 0.0f, 0.0f, 1.0f};
        float Metallic = 0.0f;
        float Roughness = 1.0f;
        float Opacity = 1.0f;
    };

    namespace MaterialFileDetail
    {
        inline std::string Trim(std::string value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return value.substr(first, last - first + 1);
        }

        inline bool ParseFloats(
            std::string value,
            std::size_t minimumCount,
            std::size_t maximumCount,
            MaterialColor4& out)
        {
            std::replace(value.begin(), value.end(), ',', ' ');
            std::istringstream values(value);
            float components[4]{};
            std::size_t count = 0;
            while (count < 4 && (values >> components[count]))
                ++count;
            std::string trailing;
            if (count < minimumCount || count > maximumCount || (values >> trailing))
                return false;
            for (std::size_t index = 0; index < count; ++index)
            {
                if (!std::isfinite(components[index]))
                    return false;
            }
            out = MaterialColor4{0.0f, 0.0f, 0.0f, 1.0f};
            for (std::size_t index = 0; index < count; ++index)
                out[index] = components[index];
            return true;
        }

        inline bool ParseUnitFloat(std::string_view value, float& out)
        {
            std::string text{value};
            std::istringstream values(text);
            float parsed = 0.0f;
            std::string trailing;
            if (!(values >> parsed) || (values >> trailing) || !std::isfinite(parsed) ||
                parsed < 0.0f || parsed > 1.0f)
                return false;
            out = parsed;
            return true;
        }
    }

    inline std::filesystem::path ResolveMaterialFilePath(
        const std::filesystem::path& materialPath,
        const std::filesystem::path& value)
    {
        if (value.empty())
            return {};
        if (value.is_absolute())
            return value.lexically_normal();
        return (materialPath.parent_path() / value).lexically_normal();
    }

    // Shared .artmat parser used by the renderer, resource loader, asset importer and editor.
    inline bool ParseMaterialFileText(
        std::string_view contents,
        MaterialFileData& data,
        std::string* error,
        std::string_view sourceName = {})
    {
        data = {};
        const std::string source{sourceName};
        bool hasVertex = false;
        bool hasFragment = false;
        bool hasTexture = false;
        bool hasNormal = false;
        bool hasTint = false;
        bool hasEmissive = false;
        bool hasMetallic = false;
        bool hasRoughness = false;
        bool hasOpacity = false;

        std::size_t lineNumber = 0;
        std::size_t start = 0;
        while (start <= contents.size())
        {
            const std::size_t end = contents.find('\n', start);
            std::string line{contents.substr(start, end == std::string_view::npos
                ? std::string_view::npos : end - start)};
            ++lineNumber;
            start = end == std::string_view::npos ? contents.size() + 1 : end + 1;
            line = MaterialFileDetail::Trim(std::move(line));
            if (line.empty() || line.starts_with('#'))
                continue;

            const auto separator = line.find('=');
            if (separator == std::string::npos)
            {
                if (error)
                    *error = "Expected key=value in " + source + ":" + std::to_string(lineNumber);
                return false;
            }
            const std::string key = MaterialFileDetail::Trim(line.substr(0, separator));
            const std::string value = MaterialFileDetail::Trim(line.substr(separator + 1));
            if (value.empty())
            {
                if (error)
                    *error = "Empty material value in " + source + ":" + std::to_string(lineNumber);
                return false;
            }

            bool* seen = nullptr;
            if (key == "vertex")
            {
                seen = &hasVertex;
                data.VertexShader = value;
            }
            else if (key == "fragment")
            {
                seen = &hasFragment;
                data.FragmentShader = value;
            }
            else if (key == "texture")
            {
                seen = &hasTexture;
                data.Texture = value;
            }
            else if (key == "normal")
            {
                seen = &hasNormal;
                data.NormalMap = value;
            }
            else if (key == "tint")
            {
                seen = &hasTint;
                if (!MaterialFileDetail::ParseFloats(value, 4, 4, data.Tint))
                {
                    if (error)
                        *error = "Tint must contain four finite numbers in " + source + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
            }
            else if (key == "emissive")
            {
                seen = &hasEmissive;
                if (!MaterialFileDetail::ParseFloats(value, 3, 4, data.Emissive))
                {
                    if (error)
                        *error = "Emissive must contain three or four finite numbers in " + source + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
            }
            else if (key == "metallic")
            {
                seen = &hasMetallic;
                if (!MaterialFileDetail::ParseUnitFloat(value, data.Metallic))
                {
                    if (error)
                        *error = "Metallic must be a finite number between 0 and 1 in " + source + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
            }
            else if (key == "roughness")
            {
                seen = &hasRoughness;
                if (!MaterialFileDetail::ParseUnitFloat(value, data.Roughness))
                {
                    if (error)
                        *error = "Roughness must be a finite number between 0 and 1 in " + source + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
            }
            else if (key == "opacity")
            {
                seen = &hasOpacity;
                if (!MaterialFileDetail::ParseUnitFloat(value, data.Opacity))
                {
                    if (error)
                        *error = "Opacity must be a finite number between 0 and 1 in " + source + ":" +
                            std::to_string(lineNumber);
                    return false;
                }
            }
            else
            {
                if (error)
                    *error = "Unknown material property '" + key + "' in " + source + ":" +
                        std::to_string(lineNumber);
                return false;
            }

            if (*seen)
            {
                if (error)
                    *error = "Duplicate material property '" + key + "' in " + source;
                return false;
            }
            *seen = true;
        }

        if (!hasVertex || !hasFragment)
        {
            if (error)
                *error = "Material file must specify vertex and fragment shader paths: " + source;
            return false;
        }
        return true;
    }

    inline bool ReadMaterialFileData(
        const std::filesystem::path& path,
        MaterialFileData& data,
        std::string* error)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            if (error)
                *error = "Could not open material file: " + path.string();
            return false;
        }
        std::ostringstream stream;
        stream << file.rdbuf();
        if (!file.good() && !file.eof())
        {
            if (error)
                *error = "Could not read material file: " + path.string();
            return false;
        }
        return ParseMaterialFileText(stream.str(), data, error, path.string());
    }

    inline std::string SerializeMaterialFileText(const MaterialFileData& data)
    {
        std::ostringstream output;
        output << "# Mofai material\n";
        output << "vertex = " << data.VertexShader.generic_string() << '\n';
        output << "fragment = " << data.FragmentShader.generic_string() << '\n';
        output << std::setprecision(9);
        output << "tint = " << data.Tint.x << ", " << data.Tint.y << ", " << data.Tint.z <<
            ", " << data.Tint.w << '\n';
        output << "emissive = " << data.Emissive.x << ", " << data.Emissive.y << ", " <<
            data.Emissive.z << ", " << data.Emissive.w << '\n';
        output << "metallic = " << data.Metallic << '\n';
        output << "roughness = " << data.Roughness << '\n';
        output << "opacity = " << data.Opacity << '\n';
        if (!data.Texture.empty())
            output << "texture = " << data.Texture.generic_string() << '\n';
        if (!data.NormalMap.empty())
            output << "normal = " << data.NormalMap.generic_string() << '\n';
        return output.str();
    }
}
