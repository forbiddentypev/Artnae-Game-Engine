#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace Artnae::Reflection
{
    enum class NTypeKind : std::uint8_t
    {
        Unknown,
        Class,
        Struct,
        Enum,
        Property,
        Function
    };

    using NMetadataMap = std::unordered_map<std::string, std::string>;

    [[nodiscard]] inline std::string NNormalizeTypeName(std::string_view name)
    {
        std::string normalized{name};
        while (!normalized.empty() && normalized.front() == ' ')
            normalized.erase(normalized.begin());
        while (!normalized.empty() && normalized.back() == ' ')
            normalized.pop_back();
        return normalized;
    }

    [[nodiscard]] inline NMetadataMap NParseMetadataAttributes(std::string_view raw)
    {
        NMetadataMap result;
        std::size_t index = 0;
        while (index < raw.size())
        {
            while (index < raw.size() && (raw[index] == ' ' || raw[index] == ',' || raw[index] == '\t'))
                ++index;
            if (index >= raw.size())
                break;

            std::size_t tokenStart = index;
            bool inQuotes = false;
            while (index < raw.size())
            {
                const char ch = raw[index];
                if (ch == '"' && (index == 0 || raw[index - 1] != '\\'))
                    inQuotes = !inQuotes;
                else if (ch == ',' && !inQuotes)
                    break;
                ++index;
            }

            std::string_view token = raw.substr(tokenStart, index - tokenStart);
            const std::size_t equalsPos = token.find('=');
            if (equalsPos == std::string_view::npos)
            {
                std::string key = NNormalizeTypeName(token);
                if (!key.empty())
                    result.emplace(std::move(key), "true");
            }
            else
            {
                std::string key = NNormalizeTypeName(token.substr(0, equalsPos));
                std::string value = NNormalizeTypeName(token.substr(equalsPos + 1));
                if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                    value = value.substr(1, value.size() - 2);
                if (!key.empty())
                    result.emplace(std::move(key), std::move(value));
            }
        }
        return result;
    }

    class NType
    {
    public:
        explicit NType(NTypeKind kind = NTypeKind::Unknown) noexcept : m_Kind(kind) {}
        virtual ~NType() = default;

        [[nodiscard]] NTypeKind GetKind() const noexcept { return m_Kind; }

        void SetMetadata(std::string key, std::string value = "true")
        {
            m_Metadata.insert_or_assign(std::move(key), std::move(value));
        }

        void SetMetadataMap(NMetadataMap metadata)
        {
            m_Metadata = std::move(metadata);
        }

        [[nodiscard]] bool HasMetadata(std::string_view key) const noexcept
        {
            return m_Metadata.find(std::string{key}) != m_Metadata.end();
        }

        [[nodiscard]] std::string_view GetMetadata(std::string_view key) const noexcept
        {
            const auto it = m_Metadata.find(std::string{key});
            return it == m_Metadata.end() ? std::string_view{} : std::string_view{it->second};
        }

        [[nodiscard]] const NMetadataMap& GetAllMetadata() const noexcept { return m_Metadata; }

    private:
        NTypeKind m_Kind;
        NMetadataMap m_Metadata;
    };

    template<typename T>
    [[nodiscard]] constexpr std::string_view NTypeNameOf() noexcept
    {
#if defined(__clang__)
        constexpr std::string_view sig = __PRETTY_FUNCTION__;
        constexpr std::string_view prefix = "[T = ";
        constexpr std::size_t start = sig.find(prefix);
        if constexpr (start != std::string_view::npos)
        {
            constexpr std::size_t begin = start + prefix.size();
            constexpr std::size_t end = sig.rfind(']');
            if constexpr (end != std::string_view::npos && end > begin)
                return sig.substr(begin, end - begin);
        }
        return sig;
#elif defined(__GNUC__)
        constexpr std::string_view sig = __PRETTY_FUNCTION__;
        constexpr std::string_view prefix = "[with T = ";
        constexpr std::size_t start = sig.find(prefix);
        if constexpr (start != std::string_view::npos)
        {
            constexpr std::size_t begin = start + prefix.size();
            constexpr std::size_t semi = sig.find(';', begin);
            constexpr std::size_t bracket = sig.find(']', begin);
            constexpr std::size_t end = semi < bracket ? semi : bracket;
            if constexpr (end != std::string_view::npos && end > begin)
                return sig.substr(begin, end - begin);
        }
        return sig;
#elif defined(_MSC_VER)
        constexpr std::string_view sig = __FUNCSIG__;
        constexpr std::string_view prefix = "NTypeNameOf<";
        constexpr std::size_t start = sig.find(prefix);
        if constexpr (start != std::string_view::npos)
        {
            constexpr std::size_t begin = start + prefix.size();
            constexpr std::size_t end = sig.rfind(">(void)");
            if constexpr (end != std::string_view::npos && end > begin)
                return sig.substr(begin, end - begin);
        }
        return sig;
#else
        return "unknown";
#endif
    }
}
