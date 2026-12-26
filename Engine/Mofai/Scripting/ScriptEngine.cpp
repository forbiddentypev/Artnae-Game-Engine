#include "ScriptEngine.h"

#include <Project/ProjectTemplate.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace Mofai::Scripting
{
    namespace
    {
        bool FileContainsReflectionMacros(const std::filesystem::path& header)
        {
            std::ifstream stream(header, std::ios::binary);
            if (!stream)
                return false;
            std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            return content.find("NCLASS(") != std::string::npos ||
                content.find("NSTRUCT(") != std::string::npos ||
                content.find("NENUM(") != std::string::npos;
        }

        bool IsHeaderExtension(const std::filesystem::path& path)
        {
            const std::string ext = path.extension().string();
            return ext == ".h" || ext == ".hpp" || ext == ".hh";
        }

        void AppendOutput(std::string& destination, const std::string& addition)
        {
            if (addition.empty())
                return;
            if (!destination.empty() && destination.back() != '\n')
                destination += '\n';
            destination += addition;
        }

        void AppendDiagnostics(
            std::vector<BuildDiagnostic>& destination,
            const std::vector<BuildDiagnostic>& addition)
        {
            destination.insert(destination.end(), addition.begin(), addition.end());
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

        bool IsPathInside(
            const std::filesystem::path& candidate,
            const std::filesystem::path& directory)
        {
            if (candidate.empty() || directory.empty())
                return false;
            const std::filesystem::path relative = candidate.lexically_relative(directory);
            if (relative.empty() || relative.is_absolute())
                return false;
            return *relative.begin() != "..";
        }

        std::filesystem::path NormalizeAbsolute(const std::filesystem::path& path)
        {
            if (path.empty())
                return {};
            std::error_code error;
            const auto canonical = std::filesystem::weakly_canonical(path, error);
            if (!error)
                return canonical;
            return std::filesystem::absolute(path, error).lexically_normal();
        }

        std::string Trim(std::string_view value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return std::string{value.substr(first, last - first + 1)};
        }

        // Minimal JSON reader covering the CMake File API reply structure (objects, arrays,
        // strings, booleans, numbers, and null). This keeps executable discovery independent of
        // external JSON dependencies and target names/output locations.
        struct JsonValue
        {
            enum class Type { Null, Bool, Number, String, Array, Object };

            Type ValueType = Type::Null;
            bool Boolean = false;
            double Number = 0.0;
            std::string String;
            std::vector<JsonValue> Array;
            std::map<std::string, JsonValue> Object;

            [[nodiscard]] const JsonValue* Find(std::string_view key) const
            {
                if (ValueType != Type::Object)
                    return nullptr;
                const auto it = Object.find(std::string{key});
                return it == Object.end() ? nullptr : &it->second;
            }
        };

        class JsonReader
        {
        public:
            explicit JsonReader(std::string_view text) : m_Text(text) {}

            bool Parse(JsonValue& out)
            {
                SkipWhitespace();
                if (!ParseValue(out))
                    return false;
                SkipWhitespace();
                return m_Position == m_Text.size();
            }

        private:
            void SkipWhitespace() noexcept
            {
                while (m_Position < m_Text.size())
                {
                    const char character = m_Text[m_Position];
                    if (character != ' ' && character != '\t' && character != '\r' && character != '\n')
                        break;
                    ++m_Position;
                }
            }

            bool ParseValue(JsonValue& out)
            {
                SkipWhitespace();
                if (m_Position >= m_Text.size())
                    return false;
                const char character = m_Text[m_Position];
                if (character == '{')
                    return ParseObject(out);
                if (character == '[')
                    return ParseArray(out);
                if (character == '"')
                {
                    out.ValueType = JsonValue::Type::String;
                    return ParseString(out.String);
                }
                if (m_Text.substr(m_Position, 4) == "true")
                {
                    m_Position += 4;
                    out.ValueType = JsonValue::Type::Bool;
                    out.Boolean = true;
                    return true;
                }
                if (m_Text.substr(m_Position, 5) == "false")
                {
                    m_Position += 5;
                    out.ValueType = JsonValue::Type::Bool;
                    out.Boolean = false;
                    return true;
                }
                if (m_Text.substr(m_Position, 4) == "null")
                {
                    m_Position += 4;
                    out.ValueType = JsonValue::Type::Null;
                    return true;
                }
                return ParseNumber(out);
            }

            bool ParseObject(JsonValue& out)
            {
                if (m_Position >= m_Text.size() || m_Text[m_Position] != '{')
                    return false;
                ++m_Position;
                out.ValueType = JsonValue::Type::Object;
                SkipWhitespace();
                if (m_Position < m_Text.size() && m_Text[m_Position] == '}')
                {
                    ++m_Position;
                    return true;
                }
                while (m_Position < m_Text.size())
                {
                    SkipWhitespace();
                    std::string key;
                    if (!ParseString(key))
                        return false;
                    SkipWhitespace();
                    if (m_Position >= m_Text.size() || m_Text[m_Position] != ':')
                        return false;
                    ++m_Position;
                    JsonValue value;
                    if (!ParseValue(value))
                        return false;
                    out.Object.emplace(std::move(key), std::move(value));
                    SkipWhitespace();
                    if (m_Position >= m_Text.size())
                        return false;
                    if (m_Text[m_Position] == ',')
                    {
                        ++m_Position;
                        continue;
                    }
                    if (m_Text[m_Position] == '}')
                    {
                        ++m_Position;
                        return true;
                    }
                    return false;
                }
                return false;
            }

            bool ParseArray(JsonValue& out)
            {
                if (m_Position >= m_Text.size() || m_Text[m_Position] != '[')
                    return false;
                ++m_Position;
                out.ValueType = JsonValue::Type::Array;
                SkipWhitespace();
                if (m_Position < m_Text.size() && m_Text[m_Position] == ']')
                {
                    ++m_Position;
                    return true;
                }
                while (m_Position < m_Text.size())
                {
                    JsonValue value;
                    if (!ParseValue(value))
                        return false;
                    out.Array.push_back(std::move(value));
                    SkipWhitespace();
                    if (m_Position >= m_Text.size())
                        return false;
                    if (m_Text[m_Position] == ',')
                    {
                        ++m_Position;
                        continue;
                    }
                    if (m_Text[m_Position] == ']')
                    {
                        ++m_Position;
                        return true;
                    }
                    return false;
                }
                return false;
            }

            bool ParseString(std::string& out)
            {
                if (m_Position >= m_Text.size() || m_Text[m_Position] != '"')
                    return false;
                ++m_Position;
                out.clear();
                while (m_Position < m_Text.size())
                {
                    const char character = m_Text[m_Position++];
                    if (character == '"')
                        return true;
                    if (character != '\\')
                    {
                        out.push_back(character);
                        continue;
                    }
                    if (m_Position >= m_Text.size())
                        return false;
                    const char escaped = m_Text[m_Position++];
                    switch (escaped)
                    {
                        case '"': out.push_back('"'); break;
                        case '\\': out.push_back('\\'); break;
                        case '/': out.push_back('/'); break;
                        case 'b': out.push_back('\b'); break;
                        case 'f': out.push_back('\f'); break;
                        case 'n': out.push_back('\n'); break;
                        case 'r': out.push_back('\r'); break;
                        case 't': out.push_back('\t'); break;
                        case 'u':
                        {
                            if (m_Position + 4 > m_Text.size())
                                return false;
                            unsigned int codePoint = 0;
                            for (int index = 0; index < 4; ++index)
                            {
                                const char digit = m_Text[m_Position++];
                                codePoint <<= 4;
                                if (digit >= '0' && digit <= '9')
                                    codePoint |= static_cast<unsigned int>(digit - '0');
                                else if (digit >= 'a' && digit <= 'f')
                                    codePoint |= static_cast<unsigned int>(digit - 'a' + 10);
                                else if (digit >= 'A' && digit <= 'F')
                                    codePoint |= static_cast<unsigned int>(digit - 'A' + 10);
                                else
                                    return false;
                            }
                            out.push_back(codePoint <= 0x7f ? static_cast<char>(codePoint) : '?');
                            break;
                        }
                        default:
                            return false;
                    }
                }
                return false;
            }

            bool ParseNumber(JsonValue& out)
            {
                const std::size_t start = m_Position;
                if (m_Position < m_Text.size() && m_Text[m_Position] == '-')
                    ++m_Position;
                while (m_Position < m_Text.size() &&
                       std::isdigit(static_cast<unsigned char>(m_Text[m_Position])))
                {
                    ++m_Position;
                }
                if (m_Position < m_Text.size() && m_Text[m_Position] == '.')
                {
                    ++m_Position;
                    while (m_Position < m_Text.size() &&
                           std::isdigit(static_cast<unsigned char>(m_Text[m_Position])))
                    {
                        ++m_Position;
                    }
                }
                if (m_Position < m_Text.size() &&
                    (m_Text[m_Position] == 'e' || m_Text[m_Position] == 'E'))
                {
                    ++m_Position;
                    if (m_Position < m_Text.size() &&
                        (m_Text[m_Position] == '+' || m_Text[m_Position] == '-'))
                    {
                        ++m_Position;
                    }
                    while (m_Position < m_Text.size() &&
                           std::isdigit(static_cast<unsigned char>(m_Text[m_Position])))
                    {
                        ++m_Position;
                    }
                }
                if (m_Position == start)
                    return false;
                const std::string text{m_Text.substr(start, m_Position - start)};
                char* end = nullptr;
                out.ValueType = JsonValue::Type::Number;
                out.Number = std::strtod(text.c_str(), &end);
                return end != nullptr && *end == '\0';
            }

            std::string_view m_Text;
            std::size_t m_Position = 0;
        };

        bool ReadTextFile(const std::filesystem::path& path, std::string& out)
        {
            std::ifstream stream(path, std::ios::binary);
            if (!stream)
                return false;
            out.assign(
                (std::istreambuf_iterator<char>(stream)),
                std::istreambuf_iterator<char>());
            return true;
        }

        bool ParseJsonFile(const std::filesystem::path& path, JsonValue& out)
        {
            std::string text;
            if (!ReadTextFile(path, text))
                return false;
            JsonReader reader(text);
            return reader.Parse(out);
        }

        struct ArtifactDiscovery
        {
            std::filesystem::path Executable;
            std::vector<std::filesystem::path> Executables;
            std::string TargetName;
            std::string Configuration;
        };

        ArtifactDiscovery DiscoverExecutableArtifacts(
            const std::filesystem::path& buildDirectory,
            const std::string& requestedConfiguration)
        {
            ArtifactDiscovery result;
            const std::filesystem::path replyDirectory =
                buildDirectory / ".cmake" / "api" / "v1" / "reply";
            std::error_code filesystemError;
            if (!std::filesystem::is_directory(replyDirectory, filesystemError) || filesystemError)
                return result;

            std::string newestIndexName;
            for (std::filesystem::directory_iterator it(
                     replyDirectory, std::filesystem::directory_options::skip_permission_denied,
                     filesystemError), end;
                 !filesystemError && it != end; it.increment(filesystemError))
            {
                if (!it->is_regular_file(filesystemError) || filesystemError)
                    continue;
                const std::string name = it->path().filename().string();
                if (name.starts_with("index-") && name.ends_with(".json") && name > newestIndexName)
                    newestIndexName = name;
            }
            if (newestIndexName.empty())
                return result;

            JsonValue indexJson;
            if (!ParseJsonFile(replyDirectory / newestIndexName, indexJson))
                return result;
            const JsonValue* objects = indexJson.Find("objects");
            if (!objects || objects->ValueType != JsonValue::Type::Array)
                return result;

            std::string codemodelFile;
            for (const JsonValue& object : objects->Array)
            {
                const JsonValue* kind = object.Find("kind");
                const JsonValue* jsonFile = object.Find("jsonFile");
                if (kind && kind->ValueType == JsonValue::Type::String && kind->String == "codemodel" &&
                    jsonFile && jsonFile->ValueType == JsonValue::Type::String)
                {
                    codemodelFile = jsonFile->String;
                    break;
                }
            }
            if (codemodelFile.empty())
                return result;

            JsonValue codemodel;
            if (!ParseJsonFile(replyDirectory / codemodelFile, codemodel))
                return result;
            const JsonValue* configurations = codemodel.Find("configurations");
            if (!configurations || configurations->ValueType != JsonValue::Type::Array ||
                configurations->Array.empty())
            {
                return result;
            }

            const JsonValue* chosenConfiguration = nullptr;
            if (!requestedConfiguration.empty())
            {
                for (const JsonValue& configuration : configurations->Array)
                {
                    const JsonValue* name = configuration.Find("name");
                    if (name && name->ValueType == JsonValue::Type::String &&
                        EqualsIgnoreCase(name->String, requestedConfiguration))
                    {
                        chosenConfiguration = &configuration;
                        break;
                    }
                }
            }
            if (!chosenConfiguration)
                chosenConfiguration = &configurations->Array.front();

            const JsonValue* configurationName = chosenConfiguration->Find("name");
            const std::string discoveredConfiguration =
                configurationName && configurationName->ValueType == JsonValue::Type::String
                    ? configurationName->String
                    : std::string{};
            result.Configuration = requestedConfiguration.empty()
                ? discoveredConfiguration
                : requestedConfiguration;

            const JsonValue* targets = chosenConfiguration->Find("targets");
            if (!targets || targets->ValueType != JsonValue::Type::Array)
                return result;

            struct ExecutableCandidate
            {
                std::string TargetName;
                std::filesystem::path Path;
            };
            std::vector<ExecutableCandidate> candidates;
            for (const JsonValue& targetReference : targets->Array)
            {
                const JsonValue* targetJsonFile = targetReference.Find("jsonFile");
                if (!targetJsonFile || targetJsonFile->ValueType != JsonValue::Type::String)
                    continue;
                JsonValue targetJson;
                if (!ParseJsonFile(replyDirectory / targetJsonFile->String, targetJson))
                    continue;
                const JsonValue* type = targetJson.Find("type");
                if (!type || type->ValueType != JsonValue::Type::String ||
                    type->String != "EXECUTABLE")
                {
                    continue;
                }
                const JsonValue* targetName = targetJson.Find("name");
                const std::string name = targetName && targetName->ValueType == JsonValue::Type::String
                    ? targetName->String
                    : std::string{};
                const JsonValue* artifacts = targetJson.Find("artifacts");
                if (!artifacts || artifacts->ValueType != JsonValue::Type::Array)
                    continue;
                for (const JsonValue& artifact : artifacts->Array)
                {
                    const JsonValue* artifactPath = artifact.Find("path");
                    if (!artifactPath || artifactPath->ValueType != JsonValue::Type::String ||
                        artifactPath->String.empty())
                    {
                        continue;
                    }
                    std::filesystem::path resolved{artifactPath->String};
                    if (resolved.is_relative())
                        resolved = (buildDirectory / resolved).lexically_normal();
                    else
                        resolved = resolved.lexically_normal();
                    const bool duplicate = std::any_of(candidates.begin(), candidates.end(),
                        [&](const ExecutableCandidate& existing) { return existing.Path == resolved; });
                    if (!duplicate)
                        candidates.push_back({name, std::move(resolved)});
                }
            }
            if (candidates.empty())
                return result;

            std::size_t preferredIndex = 0;
            std::filesystem::file_time_type newestTime{};
            bool foundExisting = false;
            for (std::size_t index = 0; index < candidates.size(); ++index)
            {
                std::error_code error;
                if (!std::filesystem::is_regular_file(candidates[index].Path, error) || error)
                    continue;
                const auto writeTime = std::filesystem::last_write_time(candidates[index].Path, error);
                if (error)
                    continue;
                if (!foundExisting || writeTime > newestTime)
                {
                    foundExisting = true;
                    newestTime = writeTime;
                    preferredIndex = index;
                }
            }
            result.Executable = candidates[preferredIndex].Path;
            result.TargetName = candidates[preferredIndex].TargetName;
            result.Executables.push_back(result.Executable);
            for (std::size_t index = 0; index < candidates.size(); ++index)
            {
                if (index == preferredIndex)
                    continue;
                result.Executables.push_back(candidates[index].Path);
            }
            return result;
        }

        bool WriteFileApiQuery(const std::filesystem::path& buildDirectory)
        {
            const std::filesystem::path queryDirectory =
                buildDirectory / ".cmake" / "api" / "v1" / "query";
            std::error_code error;
            std::filesystem::create_directories(queryDirectory, error);
            if (error)
                return false;
            std::ofstream query(queryDirectory / "codemodel-v2", std::ios::binary | std::ios::trunc);
            if (!query)
                return false;
            query << "{}";
            query.flush();
            return query.good();
        }

        bool VerifyBuildDirectorySource(
            const std::filesystem::path& buildDirectory,
            const std::filesystem::path& sourceDirectory,
            std::string* error)
        {
            if (error)
                error->clear();
            const std::filesystem::path cachePath = buildDirectory / "CMakeCache.txt";
            std::error_code filesystemError;
            if (!std::filesystem::is_regular_file(cachePath, filesystemError) || filesystemError)
                return true;

            std::ifstream cache(cachePath, std::ios::binary);
            if (!cache)
                return true;
            std::string line;
            while (std::getline(cache, line))
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                constexpr std::string_view prefix = "CMAKE_HOME_DIRECTORY:";
                if (!line.starts_with(prefix))
                    continue;
                const std::size_t separator = line.find('=');
                if (separator == std::string::npos)
                    continue;
                const std::filesystem::path cachedSource{line.substr(separator + 1)};
                const std::filesystem::path cachedNormalized = NormalizeAbsolute(cachedSource);
                const std::filesystem::path selectedNormalized = NormalizeAbsolute(sourceDirectory);
                if (cachedNormalized != selectedNormalized)
                {
                    if (error)
                    {
                        *error = "Build directory " + buildDirectory.string() +
                            " was configured for a different CMake project (" +
                            cachedNormalized.string() + ") than the selected CMake root (" +
                            selectedNormalized.string() +
                            "). Clear the build directory or update the project's Build directory.";
                    }
                    return false;
                }
                break;
            }
            return true;
        }

        std::string FormatProjectPath(
            const std::filesystem::path& projectDirectory,
            const std::filesystem::path& path)
        {
            if (path.empty())
                return {};
            const std::filesystem::path root = NormalizeAbsolute(projectDirectory);
            const std::filesystem::path absolute = NormalizeAbsolute(
                path.is_absolute() || projectDirectory.empty() ? path : projectDirectory / path);
            if (!root.empty() && IsPathInside(absolute, root))
                return absolute.lexically_relative(root).lexically_normal().generic_string();
            return absolute.generic_string();
        }

        std::filesystem::path ResolveStoredProjectPath(
            const std::filesystem::path& projectDirectory,
            const std::filesystem::path& stored)
        {
            if (stored.empty())
                return {};
            if (stored.is_relative() && !projectDirectory.empty())
                return (projectDirectory / stored).lexically_normal();
            return stored.lexically_normal();
        }

        bool ValidateBuildDirectoryInsideProject(
            const std::filesystem::path& projectDirectory,
            const std::filesystem::path& buildDirectory,
            std::filesystem::path& outResolved,
            std::string* error)
        {
            if (error)
                error->clear();
            outResolved.clear();
            if (projectDirectory.empty())
            {
                if (error)
                    *error = "A project directory is required to validate the build directory.";
                return false;
            }
            const std::filesystem::path root = NormalizeAbsolute(projectDirectory);
            if (root.empty())
            {
                if (error)
                    *error = "Project directory could not be resolved: " + projectDirectory.string();
                return false;
            }
            const std::filesystem::path effective = buildDirectory.empty()
                ? std::filesystem::path{".build"}
                : buildDirectory;
            const std::filesystem::path candidate = effective.is_absolute()
                ? effective
                : (root / effective);
            const std::filesystem::path resolved = NormalizeAbsolute(candidate);
            if (!IsPathInside(resolved, root))
            {
                if (error)
                {
                    *error = "Build directory must resolve inside the project root (" +
                        root.string() + "): " + resolved.string();
                }
                return false;
            }
            outResolved = resolved;
            return true;
        }

        bool IsSourceFileForOutdatedCheck(const std::filesystem::path& path)
        {
            const std::string filename = path.filename().string();
            if (filename == "CMakeLists.txt")
                return true;
            std::string extension = path.extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
            static const std::vector<std::string> extensions = {
                ".c", ".cc", ".cpp", ".cxx", ".c++", ".h", ".hh", ".hpp", ".hxx",
                ".inl", ".ipp", ".tpp", ".m", ".mm", ".rc", ".s", ".asm", ".cmake"
            };
            return std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
        }
    }

    ScriptEngine::ScriptEngine(std::filesystem::path projectDirectory)
        : ScriptEngine(std::move(projectDirectory), {}, {})
    {
    }

    ScriptEngine::ScriptEngine(
        std::filesystem::path projectDirectory,
        std::filesystem::path buildDirectory,
        std::string buildConfiguration)
        : m_ProjectDirectory(std::move(projectDirectory)),
          m_ConfiguredBuildDirectory(std::move(buildDirectory)),
          m_BuildConfiguration(std::move(buildConfiguration))
    {
        if (m_ConfiguredBuildDirectory.empty())
            m_BuildDirectory = m_ProjectDirectory / ".build";
        else if (m_ConfiguredBuildDirectory.is_relative())
            m_BuildDirectory = (m_ProjectDirectory / m_ConfiguredBuildDirectory).lexically_normal();
        else
            m_BuildDirectory = m_ConfiguredBuildDirectory.lexically_normal();
    }

    std::filesystem::path ScriptEngine::ResolveCMakeListsFile() const
    {
        if (m_ProjectDirectory.empty())
            return {};
        return (m_ProjectDirectory / "CMakeLists.txt").lexically_normal();
    }

    std::filesystem::path ScriptEngine::ResolveCMakeProjectRoot() const
    {
        return m_ProjectDirectory;
    }

    std::filesystem::path ScriptEngine::FindHeaderToolExecutable() const
    {
        const std::filesystem::path root = ResolveCMakeProjectRoot();
#ifdef _WIN32
        const char* exeName = "MofaiHeaderTool.exe";
#else
        const char* exeName = "MofaiHeaderTool";
#endif
        std::vector<std::filesystem::path> candidates{
            root / ".build" / "bin" / exeName,
            root / ".build" / "bin" / "Debug" / exeName,
            root / ".build" / "bin" / "Release" / exeName,
            root / ".build" / "bin" / "RelWithDebInfo" / exeName,
            root / "build" / "bin" / exeName,
            root / "build" / "bin" / "Debug" / exeName,
            root / "build" / "bin" / "Release" / exeName,
            root / "build" / "bin" / "RelWithDebInfo" / exeName
        };
        const std::filesystem::path sdkDirectory = DiscoverEngineSdkDirectory();
        if (!sdkDirectory.empty())
        {
            const std::filesystem::path buildBin = (sdkDirectory / ".." / ".." / "bin").lexically_normal();
            candidates.push_back(buildBin / exeName);
            candidates.push_back(buildBin / "Debug" / exeName);
            candidates.push_back(buildBin / "Release" / exeName);
            candidates.push_back(buildBin / "RelWithDebInfo" / exeName);
            candidates.push_back((sdkDirectory / ".." / ".." / ".." / "bin" / exeName).lexically_normal());
        }
        std::error_code error;
        for (const auto& candidate : candidates)
        {
            if (std::filesystem::is_regular_file(candidate, error))
                return candidate;
        }
        return {};
    }

    BuildResult ScriptEngine::GenerateReflectionForHeader(
        const std::filesystem::path& header,
        const std::filesystem::path& outputDirectory,
        const std::vector<std::filesystem::path>& includeDirectories)
    {
        const std::filesystem::path headerTool = FindHeaderToolExecutable();
        if (headerTool.empty())
            return {false, "MofaiHeaderTool executable was not found in the project build directory.", {}};

        const std::filesystem::path root = ResolveCMakeProjectRoot();
        const std::filesystem::path resolvedOutDir = outputDirectory.empty()
            ? (root / "build" / "GeneratedReflection")
            : outputDirectory;

        std::vector<std::filesystem::path> includes = includeDirectories;
        std::error_code error;
        const std::filesystem::path engineMofai = root / "Engine" / "Mofai";
        if (std::filesystem::is_directory(engineMofai, error))
            includes.push_back(engineMofai);

        return m_BuildSystem.RunHeaderTool(
            headerTool,
            header,
            resolvedOutDir,
            includes,
            resolvedOutDir / (header.stem().string() + ".generated.cpp"));
    }

    BuildResult ScriptEngine::GenerateProjectReflection(const std::filesystem::path& scanRoot)
    {
        const std::filesystem::path targetRoot = scanRoot.empty() ? m_ProjectDirectory : scanRoot;
        std::error_code error;
        if (!std::filesystem::is_directory(targetRoot, error))
            return {true, {}, {}};

        std::vector<std::filesystem::path> reflectedHeaders;
        for (std::filesystem::recursive_directory_iterator it(
                 targetRoot, std::filesystem::directory_options::skip_permission_denied, error), end;
             it != end;
             it.increment(error))
        {
            if (error)
                break;
            if (it->is_regular_file(error) && IsHeaderExtension(it->path()) && FileContainsReflectionMacros(it->path()))
                reflectedHeaders.push_back(it->path());
        }

        if (reflectedHeaders.empty())
            return {true, {}, {}};

        const std::filesystem::path headerTool = FindHeaderToolExecutable();
        if (headerTool.empty())
            return {true, "Skipping reflection generation: MofaiHeaderTool not built yet.", {}};

        BuildResult aggregate;
        aggregate.Success = true;
        for (const auto& header : reflectedHeaders)
        {
            BuildResult step = GenerateReflectionForHeader(header);
            if (!step.Output.empty())
                AppendOutput(aggregate.Output, step.Output);
            AppendDiagnostics(aggregate.Diagnostics, step.Diagnostics);
            if (!step.Success)
                aggregate.Success = false;
        }
        return aggregate;
    }

    BuildResult ScriptEngine::BuildCurrentProject()
    {
        if (m_ProjectDirectory.empty())
            return {false, "Cannot build current project: no project directory is available.", {}};

        std::filesystem::path resolvedBuildDirectory;
        std::string buildDirError;
        if (!ValidateBuildDirectoryInsideProject(
                m_ProjectDirectory, m_ConfiguredBuildDirectory, resolvedBuildDirectory, &buildDirError))
        {
            return {false, buildDirError, {}};
        }

        const std::filesystem::path cmakeLists = ResolveCMakeListsFile();
        std::error_code filesystemError;
        if (!std::filesystem::is_regular_file(cmakeLists, filesystemError) || filesystemError)
        {
            return {false,
                "Cannot build current project: no CMakeLists.txt found at " + cmakeLists.string() + ".",
                {}};
        }
        const std::filesystem::path sourceDirectory = cmakeLists.parent_path();

        std::string sourceMismatchError;
        if (!VerifyBuildDirectorySource(resolvedBuildDirectory, sourceDirectory, &sourceMismatchError))
            return {false, sourceMismatchError, {}};

        BuildResult reflectionResult = GenerateProjectReflection(m_ProjectDirectory);
        if (!reflectionResult.Success)
            return reflectionResult;

        BuildResult combined;
        AppendOutput(combined.Output, reflectionResult.Output);
        AppendDiagnostics(combined.Diagnostics, reflectionResult.Diagnostics);

        std::string metadataWarning;
        if (!WriteFileApiQuery(resolvedBuildDirectory))
            metadataWarning = "Warning: could not prepare CMake File API query in " +
                resolvedBuildDirectory.string() + "; executable discovery may be unavailable.";

        std::vector<std::string> configureArgs;
        const std::filesystem::path sdkDirectory = DiscoverEngineSdkDirectory();
        if (!sdkDirectory.empty())
            configureArgs.push_back("-DMofai_DIR=" + sdkDirectory.generic_string());
        BuildResult configureResult =
            m_BuildSystem.Configure(sourceDirectory, resolvedBuildDirectory, m_BuildConfiguration, configureArgs);
        AppendOutput(combined.Output, configureResult.Output);
        AppendDiagnostics(combined.Diagnostics, configureResult.Diagnostics);
        if (!configureResult.Success)
        {
            if (!metadataWarning.empty())
                AppendOutput(combined.Output, metadataWarning);
            combined.Success = false;
            return combined;
        }

        BuildResult buildResult = m_BuildSystem.Build(resolvedBuildDirectory, {}, m_BuildConfiguration);
        AppendOutput(combined.Output, buildResult.Output);
        AppendDiagnostics(combined.Diagnostics, buildResult.Diagnostics);
        combined.Success = buildResult.Success;
        if (!combined.Success)
        {
            if (!metadataWarning.empty())
                AppendOutput(combined.Output, metadataWarning);
            return combined;
        }

        const ArtifactDiscovery artifacts =
            DiscoverExecutableArtifacts(resolvedBuildDirectory, m_BuildConfiguration);
        combined.Executable = artifacts.Executable;
        combined.Executables = artifacts.Executables;
        combined.TargetName = artifacts.TargetName;
        combined.BuildConfiguration = artifacts.Configuration;

        ProjectBuildMetadata metadata;
        metadata.CMakeRootFile = NormalizeAbsolute(cmakeLists);
        metadata.BuildDirectory = resolvedBuildDirectory;
        metadata.BuildConfiguration = artifacts.Configuration;
        metadata.TargetName = artifacts.TargetName;
        metadata.Executable = artifacts.Executable;
        metadata.Executables = artifacts.Executables;

        std::string metadataError;
        if (!SaveBuildMetadata(m_ProjectDirectory, metadata, &metadataError))
            AppendOutput(combined.Output, "Warning: build metadata could not be saved: " + metadataError);
        if (!metadataWarning.empty())
            AppendOutput(combined.Output, metadataWarning);
        if (combined.Executables.empty())
        {
            AppendOutput(combined.Output,
                "Build succeeded, but no executable target was found in the CMake output metadata.");
        }
        return combined;
    }

    std::future<BuildResult> ScriptEngine::BuildCurrentProjectAsync()
    {
        return std::async(std::launch::async,
            [projectDir = m_ProjectDirectory, buildDir = m_ConfiguredBuildDirectory,
             configuration = m_BuildConfiguration]() {
                ScriptEngine engine(projectDir, buildDir, configuration);
                return engine.BuildCurrentProject();
            });
    }

    std::filesystem::path ScriptEngine::GetBuildMetadataPath(
        const std::filesystem::path& projectDirectory)
    {
        if (projectDirectory.empty())
            return {};
        return projectDirectory / ".mofai" / "build_metadata.txt";
    }

    bool ScriptEngine::SaveBuildMetadata(
        const std::filesystem::path& projectDirectory,
        const ProjectBuildMetadata& metadata,
        std::string* error)
    {
        if (error)
            error->clear();
        if (projectDirectory.empty())
        {
            if (error)
                *error = "A project directory is required to save build metadata.";
            return false;
        }
        const std::filesystem::path metadataPath = GetBuildMetadataPath(projectDirectory);
        std::error_code filesystemError;
        std::filesystem::create_directories(metadataPath.parent_path(), filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not create project metadata directory: " + filesystemError.message();
            return false;
        }
        std::ofstream stream(metadataPath, std::ios::binary | std::ios::trunc);
        if (!stream)
        {
            if (error)
                *error = "Could not write build metadata: " + metadataPath.string();
            return false;
        }
        stream << "mofai_build 1\n";
        if (!metadata.CMakeRootFile.empty())
            stream << "cmake_root = " << FormatProjectPath(projectDirectory, metadata.CMakeRootFile) << '\n';
        if (!metadata.BuildDirectory.empty())
            stream << "build_directory = " << FormatProjectPath(projectDirectory, metadata.BuildDirectory) << '\n';
        if (!metadata.BuildConfiguration.empty())
            stream << "build_configuration = " << metadata.BuildConfiguration << '\n';
        if (!metadata.TargetName.empty())
            stream << "target = " << metadata.TargetName << '\n';
        std::vector<std::filesystem::path> executables;
        auto addExecutable = [&](const std::filesystem::path& executable) {
            if (executable.empty())
                return;
            if (std::find(executables.begin(), executables.end(), executable) == executables.end())
                executables.push_back(executable);
        };
        addExecutable(metadata.Executable);
        for (const auto& executable : metadata.Executables)
            addExecutable(executable);
        for (const auto& executable : executables)
            stream << "executable = " << FormatProjectPath(projectDirectory, executable) << '\n';
        stream.flush();
        if (!stream.good())
        {
            if (error)
                *error = "Failed while writing build metadata: " + metadataPath.string();
            return false;
        }
        return true;
    }

    bool ScriptEngine::LoadBuildMetadata(
        const std::filesystem::path& projectDirectory,
        ProjectBuildMetadata& outMetadata,
        std::string* error)
    {
        if (error)
            error->clear();
        outMetadata = {};
        if (projectDirectory.empty())
        {
            if (error)
                *error = "A project directory is required to load build metadata.";
            return false;
        }
        const std::filesystem::path metadataPath = GetBuildMetadataPath(projectDirectory);
        std::ifstream stream(metadataPath, std::ios::binary);
        if (!stream)
        {
            if (error)
                *error = "Build metadata not found: " + metadataPath.string();
            return false;
        }
        std::string line;
        if (!std::getline(stream, line))
        {
            if (error)
                *error = "Build metadata file is empty: " + metadataPath.string();
            return false;
        }
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line != "mofai_build 1")
        {
            if (error)
                *error = "Unsupported build metadata header: " + line;
            return false;
        }
        while (std::getline(stream, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty())
                continue;
            const std::size_t separator = line.find('=');
            if (separator == std::string::npos)
            {
                if (error)
                    *error = "Malformed build metadata line: " + line;
                return false;
            }
            const std::string key = Trim(std::string_view{line}.substr(0, separator));
            const std::string value = Trim(std::string_view{line}.substr(separator + 1));
            if (key == "cmake_root")
                outMetadata.CMakeRootFile = ResolveStoredProjectPath(projectDirectory, value);
            else if (key == "build_directory")
                outMetadata.BuildDirectory = ResolveStoredProjectPath(projectDirectory, value);
            else if (key == "build_configuration")
                outMetadata.BuildConfiguration = value;
            else if (key == "target")
                outMetadata.TargetName = value;
            else if (key == "executable")
            {
                const auto resolved = ResolveStoredProjectPath(projectDirectory, value);
                if (outMetadata.Executables.empty())
                    outMetadata.Executable = resolved;
                outMetadata.Executables.push_back(resolved);
            }
            else
            {
                if (error)
                    *error = "Unknown build metadata key: " + key;
                return false;
            }
        }
        return true;
    }

    bool ScriptEngine::IsBuildOutdated(
        const std::filesystem::path& projectDirectory,
        const ProjectBuildMetadata& metadata,
        std::string_view expectedBuildConfiguration,
        const std::filesystem::path& expectedBuildDirectory)
    {
        const std::filesystem::path expectedCMakeLists = projectDirectory.empty()
            ? std::filesystem::path{}
            : NormalizeAbsolute(projectDirectory / "CMakeLists.txt");
        if (!expectedCMakeLists.empty() && !metadata.CMakeRootFile.empty())
        {
            const std::filesystem::path recorded = NormalizeAbsolute(metadata.CMakeRootFile);
            if (recorded != expectedCMakeLists)
                return true;
        }
        if (!expectedBuildConfiguration.empty() &&
            !EqualsIgnoreCase(metadata.BuildConfiguration, expectedBuildConfiguration))
        {
            return true;
        }
        if (!expectedBuildDirectory.empty())
        {
            const std::filesystem::path expected = NormalizeAbsolute(expectedBuildDirectory);
            const std::filesystem::path recorded = NormalizeAbsolute(metadata.BuildDirectory);
            if (recorded.empty() || expected != recorded)
                return true;
        }
        if (metadata.Executable.empty())
            return false;
        std::error_code filesystemError;
        if (!std::filesystem::is_regular_file(metadata.Executable, filesystemError) || filesystemError)
            return false;
        const auto executableTime = std::filesystem::last_write_time(metadata.Executable, filesystemError);
        if (filesystemError)
            return false;

        bool outdated = false;
        auto checkFile = [&](const std::filesystem::path& path) {
            if (outdated || !IsSourceFileForOutdatedCheck(path))
                return;
            std::error_code error;
            const auto writeTime = std::filesystem::last_write_time(path, error);
            if (!error && writeTime > executableTime)
                outdated = true;
        };
        if (!expectedCMakeLists.empty())
            checkFile(expectedCMakeLists);

        const std::filesystem::path root = NormalizeAbsolute(projectDirectory);
        const std::filesystem::path buildDirectory = NormalizeAbsolute(metadata.BuildDirectory);
        std::vector<std::filesystem::path> excludedDirectories;
        if (!buildDirectory.empty())
            excludedDirectories.push_back(buildDirectory);
        if (!root.empty())
        {
            excludedDirectories.push_back(root / ".mofai");
            excludedDirectories.push_back(root / ".build");
        }

        auto scanRoot = [&](const std::filesystem::path& scanDirectory) {
            if (outdated || scanDirectory.empty())
                return;
            std::error_code error;
            if (!std::filesystem::is_directory(scanDirectory, error) || error)
                return;
            for (std::filesystem::recursive_directory_iterator it(
                     scanDirectory, std::filesystem::directory_options::skip_permission_denied,
                     error), end;
                 !error && it != end && !outdated; it.increment(error))
            {
                const std::filesystem::path entryPath = it->path().lexically_normal();
                std::error_code statusError;
                const bool isDirectory = it->is_directory(statusError);
                if (statusError)
                {
                    it.disable_recursion_pending();
                    continue;
                }
                if (isDirectory)
                {
                    const std::string name = entryPath.filename().string();
                    const bool hidden = !name.empty() && name.front() == '.';
                    const bool excluded = std::any_of(excludedDirectories.begin(), excludedDirectories.end(),
                        [&](const std::filesystem::path& directory) {
                            return !directory.empty() && entryPath == directory;
                        });
                    if (hidden || excluded || name == "node_modules")
                        it.disable_recursion_pending();
                    continue;
                }
                if (it->is_regular_file(statusError) && !statusError)
                    checkFile(entryPath);
            }
        };

        scanRoot(root);
        return outdated;
    }
}
