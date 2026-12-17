#pragma once

#include "NObject.h"
#include "NType.h"

#include <any>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeindex>
#include <utility>

namespace Artnae::Reflection
{
    class NProperty final : public NType
    {
    public:
        using Getter = std::function<std::any(const NObject&)>;
        using Setter = std::function<bool(NObject&, const std::any&)>;

        NProperty(
            std::string name,
            std::string typeName,
            Getter getter = {},
            Setter setter = {},
            std::type_index valueType = std::type_index(typeid(void)),
            std::string access = "public")
            : NType(NTypeKind::Property),
              m_Name(std::move(name)),
              m_TypeName(std::move(typeName)),
              m_Access(std::move(access)),
              m_ValueType(valueType),
              m_Getter(std::move(getter)),
              m_Setter(std::move(setter))
        {
        }

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetTypeName() const noexcept { return m_TypeName; }
        [[nodiscard]] const std::string& GetAccess() const noexcept { return m_Access; }
        [[nodiscard]] std::type_index GetValueType() const noexcept { return m_ValueType; }
        [[nodiscard]] bool IsReadable() const noexcept { return static_cast<bool>(m_Getter); }
        [[nodiscard]] bool IsWritable() const noexcept { return static_cast<bool>(m_Setter); }

        [[nodiscard]] std::any Get(const NObject& owner) const
        {
            if (!m_Getter)
                throw std::bad_function_call{};
            return m_Getter(owner);
        }

        [[nodiscard]] bool Set(NObject& owner, const std::any& value) const
        {
            return m_Setter ? m_Setter(owner, value) : false;
        }

        template<typename T, typename Owner>
        [[nodiscard]] static NProperty FromMember(
            std::string name,
            T Owner::* member,
            std::string declaredTypeName = {},
            std::string access = "public")
        {
            static_assert(std::is_base_of_v<NObject, Owner>,
                "Reflected properties must belong to an NObject-derived class");

            Getter getter;
            if constexpr (std::is_copy_constructible_v<T>)
            {
                getter = [member](const NObject& object) -> std::any {
                    const auto* typed = dynamic_cast<const Owner*>(&object);
                    if (!typed)
                        return {};
                    return std::any{typed->*member};
                };
            }

            Setter setter;
            if constexpr (!std::is_const_v<T> && std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>)
            {
                setter = [member](NObject& object, const std::any& value) -> bool {
                    auto* typed = dynamic_cast<Owner*>(&object);
                    if (!typed || !value.has_value())
                        return false;
                    if (const auto* typedValue = std::any_cast<T>(&value))
                    {
                        typed->*member = *typedValue;
                        return true;
                    }
                    return false;
                };
            }

            std::string typeName = declaredTypeName.empty()
                ? NNormalizeTypeName(NTypeNameOf<T>())
                : NNormalizeTypeName(declaredTypeName);

            return NProperty{
                std::move(name),
                std::move(typeName),
                std::move(getter),
                std::move(setter),
                std::type_index(typeid(std::decay_t<T>)),
                std::move(access)
            };
        }

        [[nodiscard]] static NProperty FromMetadata(
            std::string name,
            std::string declaredTypeName,
            std::string access = "private")
        {
            return NProperty{
                std::move(name),
                NNormalizeTypeName(declaredTypeName),
                {},
                {},
                std::type_index(typeid(void)),
                std::move(access)
            };
        }

    private:
        std::string m_Name;
        std::string m_TypeName;
        std::string m_Access;
        std::type_index m_ValueType;
        Getter m_Getter;
        Setter m_Setter;
    };
}
