#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#if !defined(_WIN32)
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace
{
    struct SourceLocationInfo
    {
        std::string File;
        int Line = 0;
        int Column = 0;
    };

    struct AstNode
    {
        int Depth = 0;
        std::string Content;
        std::string Kind;
        SourceLocationInfo Location;
        bool InTargetHeader = false;
        std::deque<AstNode> Children;
    };

    struct ParsedParameter
    {
        std::string Name;
        std::string TypeName;
    };

    struct ParsedProperty
    {
        std::string Name;
        std::string TypeName;
        std::string Access = "public";
        std::string Metadata;
        bool Reflected = false;
        int Line = 0;
        int Column = 0;
    };

    struct ParsedFunction
    {
        std::string Name;
        std::string ReturnType;
        std::vector<ParsedParameter> Parameters;
        std::string Metadata;
        bool IsConst = false;
        bool IsStatic = false;
        bool IsVariadic = false;
        int Line = 0;
        int Column = 0;
    };

    struct ParsedClass
    {
        std::string Name;
        std::string QualifiedName;
        std::vector<std::string> Bases;
        std::string Metadata;
        std::vector<ParsedProperty> Properties;
        std::vector<ParsedFunction> Functions;
        bool HasNClass = false;
        int Line = 0;
        int Column = 0;
    };

    struct ParsedStruct
    {
        std::string QualifiedName;
        std::string Metadata;
        std::vector<ParsedProperty> Fields;
        int Line = 0;
        int Column = 0;
    };

    struct ParsedEnumEntry
    {
        std::string Name;
        std::int64_t Value = 0;
    };

    struct ParsedEnum
    {
        std::string QualifiedName;
        std::string UnderlyingType = "int";
        std::string Metadata;
        std::vector<ParsedEnumEntry> Entries;
        int Line = 0;
        int Column = 0;
    };

    struct HeaderAnalysis
    {
        std::vector<ParsedClass> Classes;
        std::vector<ParsedStruct> Structs;
        std::vector<ParsedEnum> Enums;
        std::unordered_map<std::string, std::vector<std::string>> AllClassBases;
        std::vector<std::string> Diagnostics;
    };

    struct CliOptions
    {
        std::filesystem::path HeaderPath;
        std::filesystem::path OutputDirectory;
        std::filesystem::path OutputFile;
        std::string HeaderInclude;
        std::string ClangExecutable = "clang++";
        std::vector<std::filesystem::path> IncludeDirectories;
    };

    std::string_view TrimView(std::string_view text) noexcept
    {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
            text.remove_prefix(1);
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())))
            text.remove_suffix(1);
        return text;
    }

    std::string Trim(std::string_view text)
    {
        return std::string{TrimView(text)};
    }

    std::string EscapeCppString(std::string_view text)
    {
        std::string escaped;
        escaped.reserve(text.size() + 8);
        for (const char ch : text)
        {
            switch (ch)
            {
                case '\\': escaped += "\\\\"; break;
                case '"': escaped += "\\\""; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\t': escaped += "\\t"; break;
                default: escaped += ch; break;
            }
        }
        return escaped;
    }

    std::string SanitizeIdentifier(std::string_view text)
    {
        std::string out;
        out.reserve(text.size());
        for (const char ch : text)
        {
            if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_')
                out += ch;
            else
                out += '_';
        }
        return out;
    }

    std::uint64_t Fnv1a64(std::string_view text) noexcept
    {
        std::uint64_t hash = 14695981039346656037ULL;
        for (const unsigned char ch : text)
        {
            hash ^= ch;
            hash *= 1099511628211ULL;
        }
        return hash;
    }

    std::string NormalizePathString(const std::filesystem::path& path)
    {
        std::error_code error;
        const auto canonical = std::filesystem::weakly_canonical(path, error);
        if (!error)
            return canonical.lexically_normal().generic_string();
        return std::filesystem::absolute(path).lexically_normal().generic_string();
    }

    bool PathsReferToSameFile(const std::filesystem::path& left, const std::filesystem::path& right)
    {
        if (left.empty() || right.empty())
            return false;
        std::error_code error;
        if (std::filesystem::equivalent(left, right, error) && !error)
            return true;
        return NormalizePathString(left) == NormalizePathString(right);
    }

    std::pair<std::string, int> ExecuteProcess(const std::vector<std::string>& args)
    {
#if !defined(_WIN32)
        int pipeFds[2]{-1, -1};
        if (pipe(pipeFds) != 0)
            return {"MHT: failed to create pipe for clang++", -1};

        const pid_t pid = fork();
        if (pid < 0)
        {
            close(pipeFds[0]);
            close(pipeFds[1]);
            return {"MHT: failed to fork clang++ process", -1};
        }

        if (pid == 0)
        {
            close(pipeFds[0]);
            dup2(pipeFds[1], STDOUT_FILENO);
            dup2(pipeFds[1], STDERR_FILENO);
            close(pipeFds[1]);

            setenv("CCACHE_DISABLE", "1", 1);

            std::vector<char*> argv;
            argv.reserve(args.size() + 1);
            for (const std::string& arg : args)
                argv.push_back(const_cast<char*>(arg.c_str()));
            argv.push_back(nullptr);

            execvp(argv[0], argv.data());
            _exit(127);
        }

        close(pipeFds[1]);
        std::string output;
        std::array<char, 8192> buffer{};
        while (true)
        {
            const ssize_t bytesRead = read(pipeFds[0], buffer.data(), buffer.size());
            if (bytesRead <= 0)
                break;
            output.append(buffer.data(), static_cast<std::size_t>(bytesRead));
        }
        close(pipeFds[0]);

        int status = 0;
        if (waitpid(pid, &status, 0) < 0)
            return {output, -1};
        if (WIFEXITED(status))
            return {std::move(output), WEXITSTATUS(status)};
        return {std::move(output), -1};
#else
        std::ostringstream cmd;
        for (std::size_t i = 0; i < args.size(); ++i)
        {
            if (i > 0)
                cmd << ' ';
            cmd << '"' << args[i] << '"';
        }
        cmd << " 2>&1";
        FILE* pipe = _popen(cmd.str().c_str(), "r");
        if (!pipe)
            return {"MHT: failed to start clang++", -1};
        std::string output;
        std::array<char, 4096> buffer{};
        while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe))
            output += buffer.data();
        const int status = _pclose(pipe);
        return {std::move(output), status};
#endif
    }

    std::optional<std::pair<std::string, std::string>> ExtractQuotedTypePair(
        std::string_view text,
        std::size_t startPos,
        std::size_t* outEndPos = nullptr)
    {
        const std::size_t q1 = text.find('\'', startPos);
        if (q1 == std::string_view::npos)
            return std::nullopt;
        const std::size_t q2 = text.find('\'', q1 + 1);
        if (q2 == std::string_view::npos)
            return std::nullopt;

        std::string first{text.substr(q1 + 1, q2 - q1 - 1)};
        std::string canonical = first;
        std::size_t endPos = q2 + 1;

        if (endPos + 1 < text.size() && text[endPos] == ':' && text[endPos + 1] == '\'')
        {
            const std::size_t q3 = text.find('\'', endPos + 2);
            if (q3 != std::string_view::npos)
            {
                canonical = std::string{text.substr(endPos + 2, q3 - (endPos + 2))};
                endPos = q3 + 1;
            }
        }
        if (outEndPos)
            *outEndPos = endPos;
        return std::make_pair(std::move(first), std::move(canonical));
    }

    std::optional<std::string> ExtractDoubleQuotedString(std::string_view text, std::size_t startPos = 0)
    {
        const std::size_t q1 = text.find('"', startPos);
        if (q1 == std::string_view::npos)
            return std::nullopt;
        std::string result;
        for (std::size_t i = q1 + 1; i < text.size(); ++i)
        {
            if (text[i] == '\\' && i + 1 < text.size())
            {
                ++i;
                switch (text[i])
                {
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    default: result += text[i]; break;
                }
            }
            else if (text[i] == '"')
            {
                return result;
            }
            else
            {
                result += text[i];
            }
        }
        return std::nullopt;
    }

    void ParseSingleLocationToken(std::string_view token, std::string& activeFile, int& line, int& column)
    {
        token = TrimView(token);
        if (token.empty() || token == "<invalid sloc>" || token == "<built-in>" || token == "<scratch space>")
            return;
        if (token.rfind("col:", 0) == 0)
        {
            column = std::atoi(std::string{token.substr(4)}.c_str());
            return;
        }
        if (token.rfind("line:", 0) == 0)
        {
            const std::size_t colon = token.find(':', 5);
            if (colon != std::string_view::npos)
            {
                line = std::atoi(std::string{token.substr(5, colon - 5)}.c_str());
                column = std::atoi(std::string{token.substr(colon + 1)}.c_str());
            }
            return;
        }

        // Format: <path>:<line>:<col> (handle Windows drive letter like C:\... by parsing from right)
        const std::size_t lastColon = token.rfind(':');
        if (lastColon == std::string_view::npos || lastColon == 0)
            return;
        const std::size_t secondLastColon = token.rfind(':', lastColon - 1);
        if (secondLastColon == std::string_view::npos)
            return;

        const std::string_view filePart = token.substr(0, secondLastColon);
        const std::string_view linePart = token.substr(secondLastColon + 1, lastColon - secondLastColon - 1);
        const std::string_view colPart = token.substr(lastColon + 1);
        if (!filePart.empty() && filePart.front() != '<')
            activeFile = std::string{filePart};
        line = std::atoi(std::string{linePart}.c_str());
        column = std::atoi(std::string{colPart}.c_str());
    }

    SourceLocationInfo ParseAstLocation(std::string_view content, std::string& currentFile, int& currentLine)
    {
        SourceLocationInfo result{currentFile, currentLine, 1};
        const std::size_t lt = content.find('<');
        if (lt == std::string_view::npos)
            return result;

        int depth = 0;
        std::size_t gt = std::string_view::npos;
        for (std::size_t i = lt; i < content.size(); ++i)
        {
            if (content[i] == '<')
                ++depth;
            else if (content[i] == '>')
            {
                --depth;
                if (depth == 0)
                {
                    gt = i;
                    break;
                }
            }
        }
        if (gt == std::string_view::npos)
            return result;

        const std::string_view span = content.substr(lt + 1, gt - lt - 1);
        const std::size_t comma = span.find(',');
        const std::string_view firstLoc = comma == std::string_view::npos ? span : span.substr(0, comma);
        const std::string_view secondLoc = comma == std::string_view::npos ? std::string_view{} : span.substr(comma + 1);

        std::string firstFile = currentFile;
        int firstLine = currentLine;
        int firstCol = 1;
        ParseSingleLocationToken(firstLoc, firstFile, firstLine, firstCol);

        std::string secondFile = firstFile;
        int secondLine = firstLine;
        int secondCol = firstCol;
        if (!secondLoc.empty())
            ParseSingleLocationToken(secondLoc, secondFile, secondLine, secondCol);

        // If the start of a macro-annotated declaration sits inside NMacros.h, prefer its end file location.
        const bool startInNMacros = firstFile.find("NMacros.h") != std::string::npos;
        if (startInNMacros && !secondFile.empty() && secondFile.find("NMacros.h") == std::string::npos)
        {
            result.File = secondFile;
            result.Line = secondLine;
            result.Column = secondCol;
            currentFile = secondFile;
            currentLine = secondLine;
        }
        else
        {
            result.File = firstFile;
            result.Line = firstLine;
            result.Column = firstCol;
            if (!firstFile.empty() && firstFile.find("NMacros.h") == std::string::npos)
            {
                currentFile = firstFile;
                currentLine = firstLine;
            }
        }

        // Also inspect the single location token right after '>' (e.g., "line:12:11" or "col:13")
        const std::size_t afterGt = gt + 1;
        if (afterGt < content.size())
        {
            std::size_t pos = afterGt;
            while (pos < content.size() && content[pos] == ' ')
                ++pos;
            const std::size_t space = content.find(' ', pos);
            const std::string_view spellingLoc = space == std::string_view::npos
                ? content.substr(pos)
                : content.substr(pos, space - pos);
            if (spellingLoc.rfind("line:", 0) == 0 || spellingLoc.rfind("col:", 0) == 0)
            {
                int spLine = result.Line;
                int spCol = result.Column;
                ParseSingleLocationToken(spellingLoc, result.File, spLine, spCol);
                result.Line = spLine;
                result.Column = spCol;
                currentLine = spLine;
            }
        }
        return result;
    }

    std::string ExtractKind(std::string_view content)
    {
        const std::size_t space = content.find(' ');
        return std::string{space == std::string_view::npos ? content : content.substr(0, space)};
    }

    std::string ExtractLastWordBefore(std::string_view text, std::size_t endPos)
    {
        while (endPos > 0 && std::isspace(static_cast<unsigned char>(text[endPos - 1])))
            --endPos;
        std::size_t start = endPos;
        while (start > 0 && !std::isspace(static_cast<unsigned char>(text[start - 1])))
            --start;
        return std::string{text.substr(start, endPos - start)};
    }

    AstNode ParseAstTree(const std::string& dumpOutput, const std::filesystem::path& targetHeader)
    {
        AstNode root;
        root.Depth = 0;
        root.Kind = "TranslationUnitDecl";

        std::vector<AstNode*> stack;
        stack.push_back(&root);

        std::string currentFile;
        int currentLine = 1;

        std::istringstream stream(dumpOutput);
        std::string line;
        while (std::getline(stream, line))
        {
            if (line.empty())
                continue;

            std::size_t prefixLen = 0;
            while (prefixLen + 1 < line.size())
            {
                const char a = line[prefixLen];
                const char b = line[prefixLen + 1];
                if ((a == '|' || a == ' ') && b == ' ')
                {
                    prefixLen += 2;
                }
                else if ((a == '|' || a == '`') && b == '-')
                {
                    prefixLen += 2;
                    break;
                }
                else
                {
                    break;
                }
            }

            if (prefixLen == 0)
            {
                if (line.rfind("TranslationUnitDecl", 0) == 0)
                    root.Content = line;
                continue;
            }

            const int depth = static_cast<int>(prefixLen / 2);
            std::string content = line.substr(prefixLen);

            AstNode node;
            node.Depth = depth;
            node.Kind = ExtractKind(content);
            node.Location = ParseAstLocation(content, currentFile, currentLine);
            if (!node.Location.File.empty())
            {
                const std::filesystem::path nodeFile{node.Location.File};
                node.InTargetHeader = PathsReferToSameFile(nodeFile, targetHeader);
            }
            node.Content = std::move(content);

            while (stack.size() > static_cast<std::size_t>(depth))
                stack.pop_back();

            AstNode* parent = stack.back();
            parent->Children.push_back(std::move(node));
            stack.push_back(&parent->Children.back());
        }
        return root;
    }

    bool IsImplicitNode(const AstNode& node)
    {
        return node.Content.find(" implicit ") != std::string::npos;
    }

    std::optional<std::string> FindAnnotateAttr(const AstNode& node, std::string_view expectedPrefix)
    {
        for (const AstNode& child : node.Children)
        {
            if (child.Kind == "AnnotateAttr")
            {
                const std::size_t q1 = child.Content.find('"');
                const std::size_t q2 = child.Content.rfind('"');
                if (q1 != std::string::npos && q2 != std::string::npos && q2 > q1)
                {
                    const std::string value = child.Content.substr(q1 + 1, q2 - q1 - 1);
                    if (value.rfind(expectedPrefix, 0) == 0)
                        return value.substr(expectedPrefix.size());
                }
            }
        }
        return std::nullopt;
    }

    std::optional<std::string> FindMarkerStringLiteral(const AstNode& varDeclNode)
    {
        if (auto value = ExtractDoubleQuotedString(varDeclNode.Content))
            return value;
        for (const AstNode& child : varDeclNode.Children)
        {
            if (auto value = FindMarkerStringLiteral(child))
                return value;
        }
        return std::nullopt;
    }

    std::string QualifyName(const std::vector<std::string>& namespaces, std::string_view name)
    {
        std::string result;
        for (const std::string& ns : namespaces)
        {
            if (!result.empty())
                result += "::";
            result += ns;
        }
        if (!name.empty())
        {
            if (!result.empty())
                result += "::";
            result += name;
        }
        return result;
    }

    std::string StripPrefix(std::string_view text)
    {
        while (!text.empty() && text.front() == ':')
            text.remove_prefix(1);
        return std::string{text};
    }

    bool InheritsFromNObject(
        const std::string& qualifiedName,
        const std::unordered_map<std::string, std::vector<std::string>>& baseMap,
        std::unordered_set<std::string>& visited)
    {
        const std::string normalized = StripPrefix(qualifiedName);
        if (normalized == "Mofai::Reflection::NObject" || normalized == "NObject")
            return true;
        if (!visited.insert(normalized).second)
            return false;

        const auto it = baseMap.find(normalized);
        if (it == baseMap.end())
            return false;

        for (const std::string& base : it->second)
        {
            if (InheritsFromNObject(base, baseMap, visited))
                return true;
        }
        return false;
    }

    std::string ExtractReturnTypeFromSignature(std::string_view signature)
    {
        // Clang method type string looks like: "int (int, float) const" or "void ()"
        int parenDepth = 0;
        std::size_t paramStart = std::string_view::npos;
        for (std::size_t i = signature.size(); i > 0; --i)
        {
            const char ch = signature[i - 1];
            if (ch == ')')
                ++parenDepth;
            else if (ch == '(')
            {
                --parenDepth;
                if (parenDepth == 0)
                {
                    paramStart = i - 1;
                    break;
                }
            }
        }
        if (paramStart == std::string_view::npos)
            return Trim(signature);
        return Trim(signature.substr(0, paramStart));
    }

    bool SignatureIsConst(std::string_view signature)
    {
        const std::size_t closeParen = signature.rfind(')');
        if (closeParen == std::string_view::npos)
            return false;
        const std::string_view suffix = signature.substr(closeParen + 1);
        return suffix.find("const") != std::string_view::npos;
    }

    std::optional<std::int64_t> ExtractIntegerConstantValue(const AstNode& node)
    {
        if (node.Kind == "ConstantExpr")
        {
            for (const AstNode& child : node.Children)
            {
                if (child.Kind == "value:")
                {
                    const std::size_t intPos = child.Content.find("Int ");
                    if (intPos != std::string::npos)
                        return std::strtoll(child.Content.c_str() + intPos + 4, nullptr, 10);
                }
            }
        }
        for (const AstNode& child : node.Children)
        {
            if (auto val = ExtractIntegerConstantValue(child))
                return val;
        }
        return std::nullopt;
    }

    std::optional<std::string> ParseBaseSpecifier(const AstNode& node)
    {
        if (node.Kind != "public" && node.Kind != "protected" && node.Kind != "private" && node.Kind != "virtual")
            return std::nullopt;
        if (auto pair = ExtractQuotedTypePair(node.Content, 0))
            return StripPrefix(pair->second);
        return std::nullopt;
    }

    void ParseClassNode(
        const AstNode& recordNode,
        const std::vector<std::string>& namespaces,
        bool isStructAnnotation,
        std::string structMetadata,
        HeaderAnalysis& analysis)
    {
        const bool isDefinition = recordNode.Content.find(" definition") != std::string::npos;
        if (!isDefinition || IsImplicitNode(recordNode))
            return;

        std::string keyword = "class";
        std::size_t kwPos = recordNode.Content.find(" class ");
        if (kwPos == std::string::npos)
        {
            kwPos = recordNode.Content.find(" struct ");
            keyword = "struct";
        }
        if (kwPos == std::string::npos)
            return;

        const std::size_t nameStart = kwPos + keyword.size() + 2;
        const std::size_t nameEnd = recordNode.Content.find(' ', nameStart);
        if (nameEnd == std::string::npos)
            return;
        const std::string name = recordNode.Content.substr(nameStart, nameEnd - nameStart);
        const std::string qualifiedName = QualifyName(namespaces, name);

        std::vector<std::string> bases;
        for (const AstNode& child : recordNode.Children)
        {
            if (auto baseName = ParseBaseSpecifier(child))
                bases.push_back(*baseName);
        }
        analysis.AllClassBases[qualifiedName] = bases;

        if (!recordNode.InTargetHeader)
            return;

        ParsedClass parsedClass;
        parsedClass.Name = name;
        parsedClass.QualifiedName = qualifiedName;
        parsedClass.Bases = std::move(bases);
        parsedClass.Line = recordNode.Location.Line;
        parsedClass.Column = recordNode.Location.Column;

        std::string currentAccess = (keyword == "struct") ? "public" : "private";
        ParsedStruct parsedStruct;
        parsedStruct.QualifiedName = qualifiedName;
        parsedStruct.Metadata = std::move(structMetadata);
        parsedStruct.Line = recordNode.Location.Line;
        parsedStruct.Column = recordNode.Location.Column;

        for (const AstNode& child : recordNode.Children)
        {
            if (child.Kind == "AccessSpecDecl")
            {
                const std::size_t accessPos = child.Content.rfind("access:");
                if (child.Content.find("public") != std::string::npos)
                    currentAccess = "public";
                else if (child.Content.find("protected") != std::string::npos)
                    currentAccess = "protected";
                else if (child.Content.find("private") != std::string::npos)
                    currentAccess = "private";
                (void)accessPos;
                continue;
            }

            if (child.Kind == "CXXMethodDecl" && !IsImplicitNode(child))
            {
                const std::size_t quoteStart = child.Content.find('\'');
                if (quoteStart == std::string::npos)
                    continue;
                const std::string methodName = ExtractLastWordBefore(child.Content, quoteStart);

                if (methodName == "NMofaiClassMarker_")
                {
                    parsedClass.HasNClass = true;
                    if (auto meta = FindAnnotateAttr(child, "mofai:class:"))
                        parsedClass.Metadata = *meta;
                    continue;
                }

                if (auto fnMeta = FindAnnotateAttr(child, "mofai:function:"))
                {
                    auto typePair = ExtractQuotedTypePair(child.Content, quoteStart);
                    if (!typePair)
                        continue;

                    ParsedFunction fn;
                    fn.Name = methodName;
                    fn.ReturnType = ExtractReturnTypeFromSignature(typePair->second);
                    fn.IsConst = SignatureIsConst(typePair->second);
                    fn.IsStatic = child.Content.find(" static") != std::string::npos;
                    fn.IsVariadic = typePair->second.find("...") != std::string::npos;
                    fn.Metadata = *fnMeta;
                    fn.Line = child.Location.Line;
                    fn.Column = child.Location.Column;

                    for (const AstNode& param : child.Children)
                    {
                        if (param.Kind == "ParmVarDecl")
                        {
                            const std::size_t pq = param.Content.find('\'');
                            if (pq == std::string::npos)
                                continue;
                            std::string paramName = ExtractLastWordBefore(param.Content, pq);
                            auto paramType = ExtractQuotedTypePair(param.Content, pq);
                            if (paramType)
                                fn.Parameters.push_back(ParsedParameter{std::move(paramName), paramType->second});
                        }
                    }

                    if (fn.IsVariadic)
                    {
                        analysis.Diagnostics.push_back(
                            child.Location.File + ":" + std::to_string(fn.Line) + ":" +
                            std::to_string(fn.Column) + ": error: NFUNCTION() '" + fn.Name +
                            "' cannot be variadic.");
                    }
                    else
                    {
                        parsedClass.Functions.push_back(std::move(fn));
                    }
                }
                continue;
            }

            if (child.Kind == "FieldDecl" && !IsImplicitNode(child))
            {
                const std::size_t quoteStart = child.Content.find('\'');
                if (quoteStart == std::string::npos)
                    continue;
                const std::string fieldName = ExtractLastWordBefore(child.Content, quoteStart);
                auto typePair = ExtractQuotedTypePair(child.Content, quoteStart);
                if (!typePair)
                    continue;

                const auto propMeta = FindAnnotateAttr(child, "mofai:property:");
                ParsedProperty prop;
                prop.Name = fieldName;
                prop.TypeName = typePair->second;
                prop.Access = currentAccess;
                prop.Reflected = propMeta.has_value();
                prop.Metadata = propMeta.value_or("");
                prop.Line = child.Location.Line;
                prop.Column = child.Location.Column;

                if (prop.Reflected && !prop.TypeName.empty() && prop.TypeName.back() == '&')
                {
                    analysis.Diagnostics.push_back(
                        child.Location.File + ":" + std::to_string(prop.Line) + ":" +
                        std::to_string(prop.Column) + ": error: NPROPERTY() '" + prop.Name +
                        "' does not support reference member types ('" + prop.TypeName + "').");
                    continue;
                }

                if (isStructAnnotation)
                    parsedStruct.Fields.push_back(std::move(prop));
                else
                    parsedClass.Properties.push_back(std::move(prop));
            }
        }

        if (isStructAnnotation)
            analysis.Structs.push_back(std::move(parsedStruct));
        if (parsedClass.HasNClass)
            analysis.Classes.push_back(std::move(parsedClass));
    }

    void ParseEnumNode(
        const AstNode& enumNode,
        const std::vector<std::string>& namespaces,
        std::string enumMetadata,
        HeaderAnalysis& analysis)
    {
        if (!enumNode.InTargetHeader)
            return;

        const std::size_t quoteStart = enumNode.Content.find('\'');
        std::string underlying = "int";
        if (quoteStart != std::string::npos)
        {
            if (auto pair = ExtractQuotedTypePair(enumNode.Content, quoteStart))
                underlying = pair->second;
        }
        const std::string name = quoteStart != std::string::npos
            ? ExtractLastWordBefore(enumNode.Content, quoteStart)
            : std::string{};
        if (name.empty())
            return;

        ParsedEnum parsedEnum;
        parsedEnum.QualifiedName = QualifyName(namespaces, name);
        parsedEnum.UnderlyingType = std::move(underlying);
        parsedEnum.Metadata = std::move(enumMetadata);
        parsedEnum.Line = enumNode.Location.Line;
        parsedEnum.Column = enumNode.Location.Column;

        std::int64_t nextValue = 0;
        for (const AstNode& child : enumNode.Children)
        {
            if (child.Kind == "EnumConstantDecl")
            {
                const std::size_t q = child.Content.find('\'');
                if (q == std::string::npos)
                    continue;
                const std::string entryName = ExtractLastWordBefore(child.Content, q);
                std::int64_t value = nextValue;
                if (auto explicitVal = ExtractIntegerConstantValue(child))
                    value = *explicitVal;
                parsedEnum.Entries.push_back(ParsedEnumEntry{entryName, value});
                nextValue = value + 1;
            }
        }
        analysis.Enums.push_back(std::move(parsedEnum));
    }

    void WalkAstScope(
        const AstNode& scopeNode,
        std::vector<std::string>& namespaces,
        const std::filesystem::path& targetHeader,
        HeaderAnalysis& analysis)
    {
        std::optional<std::string> pendingStructMeta;
        std::optional<std::string> pendingEnumMeta;
        int pendingLine = 0;

        for (const AstNode& child : scopeNode.Children)
        {
            if (child.Kind == "NamespaceDecl")
            {
                std::string nsName = child.Content;
                const std::size_t gt = nsName.find('>');
                if (gt != std::string::npos)
                {
                    nsName = Trim(nsName.substr(gt + 1));
                    // Format after '>': "line:col Name" or "col:N Name" or just "Name"
                    std::istringstream parts(nsName);
                    std::vector<std::string> tokens;
                    std::string tok;
                    while (parts >> tok)
                        tokens.push_back(tok);
                    std::string resolved;
                    for (const std::string& token : tokens)
                    {
                        if (token.rfind("line:", 0) == 0 || token.rfind("col:", 0) == 0 ||
                            token == "nested" || token == "inline")
                            continue;
                        resolved = token;
                        break;
                    }
                    if (!resolved.empty())
                    {
                        namespaces.push_back(resolved);
                        WalkAstScope(child, namespaces, targetHeader, analysis);
                        namespaces.pop_back();
                        continue;
                    }
                }
                WalkAstScope(child, namespaces, targetHeader, analysis);
                continue;
            }

            if (child.Kind == "VarDecl")
            {
                if (child.Content.find("NMofaiStructMarker_") != std::string::npos)
                {
                    if (auto marker = FindMarkerStringLiteral(child))
                    {
                        if (marker->rfind("mofai:struct:", 0) == 0)
                        {
                            pendingStructMeta = marker->substr(std::string_view{"mofai:struct:"}.size());
                            pendingLine = child.Location.Line;
                        }
                    }
                    continue;
                }
                if (child.Content.find("NMofaiEnumMarker_") != std::string::npos)
                {
                    if (auto marker = FindMarkerStringLiteral(child))
                    {
                        if (marker->rfind("mofai:enum:", 0) == 0)
                        {
                            pendingEnumMeta = marker->substr(std::string_view{"mofai:enum:"}.size());
                            pendingLine = child.Location.Line;
                        }
                    }
                    continue;
                }
                if (child.InTargetHeader)
                {
                    if (auto propMeta = FindAnnotateAttr(child, "mofai:property:"))
                    {
                        analysis.Diagnostics.push_back(
                            targetHeader.string() + ":" + std::to_string(child.Location.Line) + ":" +
                            std::to_string(child.Location.Column) +
                            ": error: NPROPERTY() can only be applied to non-static class or struct members.");
                    }
                }
            }

            if (child.Kind == "CXXRecordDecl")
            {
                const bool isStruct = pendingStructMeta.has_value();
                std::string meta = isStruct ? *pendingStructMeta : std::string{};
                pendingStructMeta.reset();
                ParseClassNode(child, namespaces, isStruct, std::move(meta), analysis);
                if (!IsImplicitNode(child) && child.Content.find(" definition") != std::string::npos)
                {
                    // Also inspect nested reflected enums/structs inside classes
                    const std::size_t kwPos = child.Content.find(" class ") != std::string::npos
                        ? child.Content.find(" class ")
                        : child.Content.find(" struct ");
                    if (kwPos != std::string::npos)
                    {
                        const std::size_t nsStart = kwPos + (child.Content.find(" class ") != std::string::npos ? 7 : 8);
                        const std::size_t nsEnd = child.Content.find(' ', nsStart);
                        if (nsEnd != std::string::npos)
                        {
                            namespaces.push_back(child.Content.substr(nsStart, nsEnd - nsStart));
                            WalkAstScope(child, namespaces, targetHeader, analysis);
                            namespaces.pop_back();
                        }
                    }
                }
                continue;
            }

            if (child.Kind == "EnumDecl")
            {
                if (pendingEnumMeta.has_value())
                {
                    std::string meta = *pendingEnumMeta;
                    pendingEnumMeta.reset();
                    ParseEnumNode(child, namespaces, std::move(meta), analysis);
                }
                continue;
            }

            if (pendingStructMeta.has_value())
            {
                analysis.Diagnostics.push_back(
                    targetHeader.string() + ":" + std::to_string(pendingLine) +
                    ":1: error: NSTRUCT() must immediately precede a struct or class definition.");
                pendingStructMeta.reset();
            }
            if (pendingEnumMeta.has_value())
            {
                analysis.Diagnostics.push_back(
                    targetHeader.string() + ":" + std::to_string(pendingLine) +
                    ":1: error: NENUM() must immediately precede an enum declaration.");
                pendingEnumMeta.reset();
            }
        }
    }

    std::vector<const ParsedClass*> TopologicalSortClasses(const std::vector<ParsedClass>& classes)
    {
        std::unordered_map<std::string, const ParsedClass*> byName;
        for (const ParsedClass& cls : classes)
            byName.emplace(cls.QualifiedName, &cls);

        std::vector<const ParsedClass*> ordered;
        ordered.reserve(classes.size());
        std::unordered_set<std::string> visited;

        auto visit = [&](auto& self, const ParsedClass* cls) -> void {
            if (!visited.insert(cls->QualifiedName).second)
                return;
            for (const std::string& base : cls->Bases)
            {
                const auto it = byName.find(base);
                if (it != byName.end())
                    self(self, it->second);
            }
            ordered.push_back(cls);
        };

        for (const ParsedClass& cls : classes)
            visit(visit, &cls);
        return ordered;
    }

    std::string GenerateReflectionCpp(
        const std::filesystem::path& header,
        const std::string& includeHeader,
        const HeaderAnalysis& analysis)
    {
        std::ostringstream out;
        out << "// Generated by MofaiHeaderTool. Do not edit.\n";
        out << "#include \"Reflection/Reflection.h\"\n";
        out << "#include \"" << EscapeCppString(includeHeader) << "\"\n\n";
        out << "#include <memory>\n";
        out << "#include <type_traits>\n";
        out << "#include <typeindex>\n";
        out << "#include <utility>\n";
        out << "#include <vector>\n\n";

        const std::string tagName = "HeaderTag_" + SanitizeIdentifier(header.stem().string()) + "_" +
            std::to_string(Fnv1a64(NormalizePathString(header)));

        out << "namespace\n{\n";
        out << "    struct " << tagName << " {};\n";
        out << "}\n\n";

        out << "namespace Mofai::Reflection::Detail\n{\n";
        out << "    template<>\n";
        out << "    void NReflectionRegistrar::Register<" << tagName << ">()\n";
        out << "    {\n";
        out << "        auto& registry = ::Mofai::Reflection::NRegistry::Get();\n\n";

        for (const ParsedEnum& parsedEnum : analysis.Enums)
        {
            out << "        {\n";
            out << "            auto enumDesc = std::make_unique<::Mofai::Reflection::NEnum>(\""
                << EscapeCppString(parsedEnum.QualifiedName) << "\", \""
                << EscapeCppString(parsedEnum.UnderlyingType) << "\");\n";
            if (!parsedEnum.Metadata.empty())
            {
                out << "            enumDesc->SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                    << EscapeCppString(parsedEnum.Metadata) << "\"));\n";
            }
            for (const ParsedEnumEntry& entry : parsedEnum.Entries)
            {
                out << "            enumDesc->AddEntry(\"" << EscapeCppString(entry.Name)
                    << "\", " << entry.Value << ");\n";
            }
            out << "            (void)registry.RegisterEnum(std::move(enumDesc));\n";
            out << "        }\n\n";
        }

        for (const ParsedStruct& parsedStruct : analysis.Structs)
        {
            out << "        {\n";
            out << "            auto structDesc = std::make_unique<::Mofai::Reflection::NStruct>(\""
                << EscapeCppString(parsedStruct.QualifiedName) << "\");\n";
            if (!parsedStruct.Metadata.empty())
            {
                out << "            structDesc->SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                    << EscapeCppString(parsedStruct.Metadata) << "\"));\n";
            }
            for (const ParsedProperty& field : parsedStruct.Fields)
            {
                out << "            {\n";
                out << "                auto field = ::Mofai::Reflection::NStructField::FromMember(\""
                    << EscapeCppString(field.Name) << "\", &"
                    << parsedStruct.QualifiedName << "::" << field.Name << ", \""
                    << EscapeCppString(field.TypeName) << "\");\n";
                if (!field.Metadata.empty())
                {
                    out << "                field.SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                        << EscapeCppString(field.Metadata) << "\"));\n";
                }
                out << "                structDesc->AddField(std::move(field));\n";
                out << "            }\n";
            }
            out << "            (void)registry.RegisterStruct(std::move(structDesc));\n";
            out << "        }\n\n";
        }

        const auto orderedClasses = TopologicalSortClasses(analysis.Classes);
        for (const ParsedClass* cls : orderedClasses)
        {
            std::string primaryBase = "Mofai::Reflection::NObject";
            if (!cls->Bases.empty())
                primaryBase = cls->Bases.front();

            out << "        {\n";
            out << "            const auto* baseClass = registry.FindClass(\""
                << EscapeCppString(primaryBase) << "\");\n";
            out << "            auto classDesc = std::make_unique<::Mofai::Reflection::NClass>(\""
                << EscapeCppString(cls->QualifiedName) << "\", baseClass, std::type_index(typeid("
                << cls->QualifiedName << ")));\n";
            out << "            if constexpr (std::is_default_constructible_v<" << cls->QualifiedName
                << "> && !std::is_abstract_v<" << cls->QualifiedName << ">)\n";
            out << "            {\n";
            out << "                classDesc->SetFactory([]() -> std::unique_ptr<::Mofai::Reflection::NObject> {\n";
            out << "                    return std::make_unique<" << cls->QualifiedName << ">();\n";
            out << "                });\n";
            out << "            }\n";
            if (!cls->Metadata.empty())
            {
                out << "            classDesc->SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                    << EscapeCppString(cls->Metadata) << "\"));\n";
            }

            for (const ParsedProperty& prop : cls->Properties)
            {
                if (prop.Reflected)
                {
                    out << "            {\n";
                    out << "                auto property = ::Mofai::Reflection::NProperty::FromMember(\""
                        << EscapeCppString(prop.Name) << "\", &" << cls->QualifiedName << "::" << prop.Name
                        << ", \"" << EscapeCppString(prop.TypeName) << "\", \""
                        << EscapeCppString(prop.Access) << "\");\n";
                    if (!prop.Metadata.empty())
                    {
                        out << "                property.SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                            << EscapeCppString(prop.Metadata) << "\"));\n";
                    }
                    out << "                classDesc->AddProperty(std::move(property));\n";
                    out << "            }\n";
                }
                else
                {
                    out << "            classDesc->AddUnreflectedMember(::Mofai::Reflection::NMemberInfo{\""
                        << EscapeCppString(prop.Name) << "\", \"" << EscapeCppString(prop.TypeName)
                        << "\", \"" << EscapeCppString(prop.Access) << "\"});\n";
                }
            }

            for (const ParsedFunction& fn : cls->Functions)
            {
                out << "            {\n";
                std::ostringstream paramList;
                std::ostringstream paramNames;
                for (std::size_t i = 0; i < fn.Parameters.size(); ++i)
                {
                    if (i > 0)
                    {
                        paramList << ", ";
                        paramNames << ", ";
                    }
                    paramList << fn.Parameters[i].TypeName;
                    paramNames << "\"" << EscapeCppString(fn.Parameters[i].Name) << "\"";
                }

                if (fn.IsStatic)
                {
                    out << "                auto function = ::Mofai::Reflection::NFunction::FromStaticMethod(\""
                        << EscapeCppString(fn.Name) << "\", static_cast<" << fn.ReturnType << " (*)("
                        << paramList.str() << ")>(&" << cls->QualifiedName << "::" << fn.Name << "), {"
                        << paramNames.str() << "}, \"" << EscapeCppString(fn.ReturnType) << "\");\n";
                }
                else
                {
                    out << "                auto function = ::Mofai::Reflection::NFunction::FromMethod(\""
                        << EscapeCppString(fn.Name) << "\", static_cast<" << fn.ReturnType << " ("
                        << cls->QualifiedName << "::*)(" << paramList.str() << ")"
                        << (fn.IsConst ? " const" : "") << ">(&" << cls->QualifiedName << "::" << fn.Name
                        << "), {" << paramNames.str() << "}, \"" << EscapeCppString(fn.ReturnType) << "\");\n";
                }
                if (!fn.Metadata.empty())
                {
                    out << "                function.SetMetadataMap(::Mofai::Reflection::NParseMetadataAttributes(\""
                        << EscapeCppString(fn.Metadata) << "\"));\n";
                }
                out << "                classDesc->AddFunction(std::move(function));\n";
                out << "            }\n";
            }

            out << "            (void)registry.RegisterClass(std::move(classDesc));\n";
            out << "        }\n\n";
        }

        out << "    }\n";
        out << "}\n\n";
        out << "namespace\n{\n";
        out << "    struct AutoRegister_" << tagName << "\n    {\n";
        out << "        AutoRegister_" << tagName << "()\n        {\n";
        out << "            ::Mofai::Reflection::Detail::NReflectionRegistrar::Register<" << tagName << ">();\n";
        out << "        }\n";
        out << "    } s_AutoRegister_" << tagName << ";\n";
        out << "}\n";
        return out.str();
    }

    bool WriteFileIfChanged(const std::filesystem::path& path, const std::string& content, std::string& error)
    {
        std::ifstream existing(path, std::ios::binary);
        if (existing)
        {
            std::string oldContent((std::istreambuf_iterator<char>(existing)), std::istreambuf_iterator<char>());
            if (oldContent == content)
                return true;
        }
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        if (!output)
        {
            error = "MHT: could not write " + path.string();
            return false;
        }
        output.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!output)
        {
            error = "MHT: failed while writing " + path.string();
            return false;
        }
        return true;
    }

    bool ParseCli(int argc, char** argv, CliOptions& options)
    {
        std::vector<std::string> positional;
        for (int i = 1; i < argc; ++i)
        {
            const std::string_view arg{argv[i]};
            if (arg == "--output" && i + 1 < argc)
                options.OutputFile = argv[++i];
            else if (arg == "--include" && i + 1 < argc)
                options.HeaderInclude = argv[++i];
            else if (arg == "--clang" && i + 1 < argc)
                options.ClangExecutable = argv[++i];
            else if (arg == "-I" && i + 1 < argc)
                options.IncludeDirectories.emplace_back(argv[++i]);
            else if (arg.rfind("-I", 0) == 0 && arg.size() > 2)
                options.IncludeDirectories.emplace_back(std::string{arg.substr(2)});
            else if (arg == "--header" && i + 1 < argc)
                options.HeaderPath = argv[++i];
            else if (arg == "--out-dir" && i + 1 < argc)
                options.OutputDirectory = argv[++i];
            else if (arg.rfind("-", 0) == 0)
            {
                std::cerr << "MHT: unknown option '" << arg << "'\n";
                return false;
            }
            else
                positional.emplace_back(arg);
        }

        if (options.HeaderPath.empty() && !positional.empty())
            options.HeaderPath = positional[0];
        if (options.OutputDirectory.empty() && positional.size() >= 2)
            options.OutputDirectory = positional[1];

        if (options.HeaderPath.empty() || (options.OutputDirectory.empty() && options.OutputFile.empty()))
        {
            std::cerr << "Usage: MofaiHeaderTool <header> <output-directory> [-I<include-dir> ...] [--output <file>]\n";
            return false;
        }
        return true;
    }

    void AppendDefaultIncludePaths(const std::filesystem::path& header, std::vector<std::filesystem::path>& includeDirs)
    {
        if (!header.parent_path().empty())
            includeDirs.push_back(header.parent_path());

        std::filesystem::path probe = header.parent_path();
        while (!probe.empty())
        {
            const std::filesystem::path engineMofai = probe / "Engine" / "Mofai";
            std::error_code error;
            if (std::filesystem::is_directory(engineMofai, error))
            {
                includeDirs.push_back(engineMofai);
                break;
            }
            const std::filesystem::path parent = probe.parent_path();
            if (parent == probe)
                break;
            probe = parent;
        }
    }
}

int main(int argc, char** argv)
{
    CliOptions options;
    if (!ParseCli(argc, argv, options))
        return 2;

    const std::filesystem::path header = std::filesystem::absolute(options.HeaderPath).lexically_normal();
    if (!std::filesystem::is_regular_file(header))
    {
        std::cerr << header.string() << ":1:1: error: Header file does not exist.\n";
        return 1;
    }

    const std::filesystem::path outputPath = !options.OutputFile.empty()
        ? std::filesystem::absolute(options.OutputFile).lexically_normal()
        : (std::filesystem::absolute(options.OutputDirectory).lexically_normal() / "MofaiGeneratedReflection.cpp");

    std::error_code error;
    std::filesystem::create_directories(outputPath.parent_path(), error);
    if (error)
    {
        std::cerr << "MHT: could not create output directory: " << error.message() << '\n';
        return 1;
    }

    AppendDefaultIncludePaths(header, options.IncludeDirectories);

    std::vector<std::string> clangArgs{
        options.ClangExecutable,
        "-std=c++20",
        "-x", "c++",
        "-fsyntax-only",
        "-fno-color-diagnostics",
        "-Wno-pragma-once-outside-header",
        "-DMF_HEADER_TOOL=1"
    };
    for (const auto& dir : options.IncludeDirectories)
    {
        clangArgs.push_back("-I");
        clangArgs.push_back(dir.string());
    }
    clangArgs.push_back("-Xclang");
    clangArgs.push_back("-ast-dump");
    clangArgs.push_back(header.string());

    auto [astOutput, exitCode] = ExecuteProcess(clangArgs);
    if (exitCode != 0)
    {
        std::cerr << header.string() << ":1:1: error: Clang failed to parse reflected header:\n" << astOutput;
        return 1;
    }

    const AstNode root = ParseAstTree(astOutput, header);
    HeaderAnalysis analysis;
    std::vector<std::string> namespaces;
    WalkAstScope(root, namespaces, header, analysis);

    for (const ParsedClass& cls : analysis.Classes)
    {
        std::unordered_set<std::string> visited;
        if (!InheritsFromNObject(cls.QualifiedName, analysis.AllClassBases, visited))
        {
            analysis.Diagnostics.push_back(
                header.string() + ":" + std::to_string(cls.Line) + ":" + std::to_string(cls.Column) +
                ": error: Class '" + cls.QualifiedName +
                "' uses NCLASS() without inheriting from Mofai::Reflection::NObject.");
        }
    }

    if (!analysis.Diagnostics.empty())
    {
        for (const std::string& diagnostic : analysis.Diagnostics)
            std::cerr << diagnostic << '\n';
        return 1;
    }

    const std::string includeHeader = options.HeaderInclude.empty()
        ? header.string()
        : options.HeaderInclude;

    std::string generatedContent;
    if (analysis.Classes.empty() && analysis.Structs.empty() && analysis.Enums.empty())
    {
        generatedContent = "// Generated by MofaiHeaderTool. No reflected declarations in " +
            header.filename().string() + ".\n";
    }
    else
    {
        generatedContent = GenerateReflectionCpp(header, includeHeader, analysis);
    }

    std::string writeError;
    if (!WriteFileIfChanged(outputPath, generatedContent, writeError))
    {
        std::cerr << writeError << '\n';
        return 1;
    }

    std::cout << "MHT: generated " << outputPath.string() << " from " << header.string() << '\n';
    return 0;
}
