#pragma once

#include "NObject.h"

#include <any>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace Artnae::Reflection
{
    class NProperty
    {
    public:
        using Getter = std::function<std::any(const NObject&)>;
        using Setter = std::function<bool(NObject&, const std::any&)>;

        NProperty(std::string name, std::string typeName, Getter getter, Setter setter = {})
            : m_Name(std::move(name)), m_TypeName(std::move(typeName)),
              m_Getter(std::move(getter)), m_Setter(std::move(setter)) {}

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetTypeName() const noexcept { return m_TypeName; }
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
        [[nodiscard]] static NProperty FromMember(std::string name, T Owner::* member)
        {
            static_assert(std::is_base_of_v<NObject, Owner>, "Reflected properties must belong to an NObject-derived class");
            return NProperty{
                std::move(name),
                NNormalizeTypeName(typeid(T).name()),
                [member](const NObject& object) -> std::any {
                    const auto* typed = dynamic_cast<const Owner*>(&object);
                    if (!typed)
                        return {};
                    return typed->*member;
                },
                [member](NObject& object, const std::any& value) -> bool {
                    auto* typed = dynamic_cast<Owner*>(&object);
                    if (!typed)
                        return false;
                    try
                    {
                        if (!value.has_value())
                            return false;
                        typed->*member = std::any_cast<T>(value);
                        return true;
                    }
                    catch (const std::bad_any_cast&)
                    {
                        return false;
                    }
                }
            };
        }

    private:
        std::string m_Name;
        std::string m_TypeName;
        Getter m_Getter;
        Setter m_Setter;
    };
}
