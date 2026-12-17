#pragma once

#include "NObject.h"

#include <any>
#include <functional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Artnae::Reflection
{
    class NFunction
    {
    public:
        using Invoker = std::function<std::any(NObject&, const std::vector<std::any>&)>;

        NFunction(std::string name, std::string returnType, Invoker invoker)
            : m_Name(std::move(name)), m_ReturnType(std::move(returnType)), m_Invoker(std::move(invoker)) {}

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetReturnType() const noexcept { return m_ReturnType; }

        [[nodiscard]] std::any Invoke(NObject& owner, const std::vector<std::any>& arguments = {}) const
        {
            if (!m_Invoker)
                throw std::bad_function_call{};
            return m_Invoker(owner, arguments);
        }

        template<typename Owner, typename Result>
        [[nodiscard]] static NFunction FromMethod(std::string name, Result (Owner::*method)(void))
        {
            static_assert(std::is_base_of_v<NObject, Owner>, "Reflected functions must belong to an NObject-derived class");
            return NFunction{std::move(name), NNormalizeTypeName(typeid(Result).name()),
                [method](NObject& object, const std::vector<std::any>& arguments) -> std::any {
                    if (!arguments.empty())
                        throw std::invalid_argument{"NFunction no-argument method received arguments"};
                    auto* typed = dynamic_cast<Owner*>(&object);
                    if (!typed)
                        throw std::bad_cast{};
                    if constexpr (std::is_void_v<Result>)
                    {
                        (typed->*method)();
                        return {};
                    }
                    else
                    {
                        return (typed->*method)();
                    }
                }};
        }

    private:
        std::string m_Name;
        std::string m_ReturnType;
        Invoker m_Invoker;
    };
}
