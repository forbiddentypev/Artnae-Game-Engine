#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>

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

    class NType
    {
    public:
        constexpr explicit NType(NTypeKind kind = NTypeKind::Unknown) noexcept : m_Kind(kind) {}

        [[nodiscard]] constexpr NTypeKind GetKind() const noexcept { return m_Kind; }

    private:
        NTypeKind m_Kind;
    };

    [[nodiscard]] inline std::string NNormalizeTypeName(std::string_view name)
    {
        std::string normalized{name};
        while (!normalized.empty() && normalized.front() == ' ')
            normalized.erase(normalized.begin());
        while (!normalized.empty() && normalized.back() == ' ')
            normalized.pop_back();
        return normalized;
    }

    template<typename T>
    [[nodiscard]] constexpr std::string_view NTypeNameOf() noexcept
    {
        return typeid(T).name();
    }
}
