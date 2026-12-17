#pragma once

#include "NObject.h"
#include "NType.h"

#include <any>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace Artnae::Reflection
{
    struct NParameterInfo
    {
        std::string Name;
        std::string TypeName;
    };

    class NFunction final : public NType
    {
    public:
        using Invoker = std::function<std::any(NObject&, const std::vector<std::any>&)>;

        NFunction(
            std::string name,
            std::string returnType,
            Invoker invoker,
            std::vector<NParameterInfo> parameters = {},
            bool isConst = false,
            bool isStatic = false)
            : NType(NTypeKind::Function),
              m_Name(std::move(name)),
              m_ReturnType(std::move(returnType)),
              m_Parameters(std::move(parameters)),
              m_IsConst(isConst),
              m_IsStatic(isStatic),
              m_Invoker(std::move(invoker))
        {
        }

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetReturnType() const noexcept { return m_ReturnType; }
        [[nodiscard]] const std::vector<NParameterInfo>& GetParameters() const noexcept { return m_Parameters; }
        [[nodiscard]] bool IsConst() const noexcept { return m_IsConst; }
        [[nodiscard]] bool IsStatic() const noexcept { return m_IsStatic; }

        [[nodiscard]] std::any Invoke(NObject& owner, const std::vector<std::any>& arguments = {}) const
        {
            if (!m_Invoker)
                throw std::bad_function_call{};
            return m_Invoker(owner, arguments);
        }

        template<typename Owner, typename Result, typename... TArgs>
        [[nodiscard]] static NFunction FromMethod(
            std::string name,
            Result (Owner::*method)(TArgs...),
            std::vector<std::string> parameterNames = {},
            std::string returnTypeName = {})
        {
            static_assert(std::is_base_of_v<NObject, Owner>,
                "Reflected functions must belong to an NObject-derived class");

            std::vector<NParameterInfo> parameters = BuildParameterInfo<TArgs...>(parameterNames);
            std::string resolvedReturn = returnTypeName.empty()
                ? NNormalizeTypeName(NTypeNameOf<Result>())
                : NNormalizeTypeName(returnTypeName);

            return NFunction{
                name,
                std::move(resolvedReturn),
                [name, method](NObject& object, const std::vector<std::any>& arguments) -> std::any {
                    auto* typed = dynamic_cast<Owner*>(&object);
                    if (!typed)
                        throw std::bad_cast{};
                    return InvokeImpl<Result, TArgs...>(
                        name,
                        arguments,
                        [typed, method](auto&&... unpacked) -> decltype(auto) {
                            return (typed->*method)(std::forward<decltype(unpacked)>(unpacked)...);
                        });
                },
                std::move(parameters),
                false,
                false
            };
        }

        template<typename Owner, typename Result, typename... TArgs>
        [[nodiscard]] static NFunction FromMethod(
            std::string name,
            Result (Owner::*method)(TArgs...) const,
            std::vector<std::string> parameterNames = {},
            std::string returnTypeName = {})
        {
            static_assert(std::is_base_of_v<NObject, Owner>,
                "Reflected functions must belong to an NObject-derived class");

            std::vector<NParameterInfo> parameters = BuildParameterInfo<TArgs...>(parameterNames);
            std::string resolvedReturn = returnTypeName.empty()
                ? NNormalizeTypeName(NTypeNameOf<Result>())
                : NNormalizeTypeName(returnTypeName);

            return NFunction{
                name,
                std::move(resolvedReturn),
                [name, method](NObject& object, const std::vector<std::any>& arguments) -> std::any {
                    const auto* typed = dynamic_cast<const Owner*>(&object);
                    if (!typed)
                        throw std::bad_cast{};
                    return InvokeImpl<Result, TArgs...>(
                        name,
                        arguments,
                        [typed, method](auto&&... unpacked) -> decltype(auto) {
                            return (typed->*method)(std::forward<decltype(unpacked)>(unpacked)...);
                        });
                },
                std::move(parameters),
                true,
                false
            };
        }

        template<typename Result, typename... TArgs>
        [[nodiscard]] static NFunction FromStaticMethod(
            std::string name,
            Result (*method)(TArgs...),
            std::vector<std::string> parameterNames = {},
            std::string returnTypeName = {})
        {
            std::vector<NParameterInfo> parameters = BuildParameterInfo<TArgs...>(parameterNames);
            std::string resolvedReturn = returnTypeName.empty()
                ? NNormalizeTypeName(NTypeNameOf<Result>())
                : NNormalizeTypeName(returnTypeName);

            return NFunction{
                name,
                std::move(resolvedReturn),
                [name, method](NObject&, const std::vector<std::any>& arguments) -> std::any {
                    return InvokeImpl<Result, TArgs...>(
                        name,
                        arguments,
                        [method](auto&&... unpacked) -> decltype(auto) {
                            return (*method)(std::forward<decltype(unpacked)>(unpacked)...);
                        });
                },
                std::move(parameters),
                false,
                true
            };
        }

    private:
        template<typename... TArgs>
        [[nodiscard]] static std::vector<NParameterInfo> BuildParameterInfo(
            const std::vector<std::string>& parameterNames)
        {
            std::vector<NParameterInfo> result;
            result.reserve(sizeof...(TArgs));
            std::size_t index = 0;
            ((result.push_back(NParameterInfo{
                index < parameterNames.size() && !parameterNames[index].empty()
                    ? parameterNames[index]
                    : ("arg" + std::to_string(index)),
                NNormalizeTypeName(NTypeNameOf<TArgs>())
            }), ++index), ...);
            return result;
        }

        template<typename TArg>
        [[nodiscard]] static std::decay_t<TArg> ExtractArg(
            const std::string& functionName,
            const std::vector<std::any>& arguments,
            std::size_t index)
        {
            using Decayed = std::decay_t<TArg>;
            const auto* value = std::any_cast<Decayed>(&arguments[index]);
            if (!value)
            {
                throw std::invalid_argument{
                    "NFunction '" + functionName + "' argument " + std::to_string(index) +
                    " expected type '" + NNormalizeTypeName(NTypeNameOf<Decayed>()) + "'"
                };
            }
            return *value;
        }

        template<typename Result, typename... TArgs, typename Callable>
        [[nodiscard]] static std::any InvokeImpl(
            const std::string& functionName,
            const std::vector<std::any>& arguments,
            Callable&& callable)
        {
            if (arguments.size() != sizeof...(TArgs))
            {
                throw std::invalid_argument{
                    "NFunction '" + functionName + "' expected " + std::to_string(sizeof...(TArgs)) +
                    " argument(s), got " + std::to_string(arguments.size())
                };
            }
            return InvokeIndexed<Result, TArgs...>(
                functionName, arguments, std::forward<Callable>(callable), std::index_sequence_for<TArgs...>{});
        }

        template<typename Result, typename... TArgs, typename Callable, std::size_t... Indices>
        [[nodiscard]] static std::any InvokeIndexed(
            const std::string& functionName,
            const std::vector<std::any>& arguments,
            Callable&& callable,
            std::index_sequence<Indices...>)
        {
            if constexpr (std::is_void_v<Result>)
            {
                callable(ExtractArg<TArgs>(functionName, arguments, Indices)...);
                return {};
            }
            else
            {
                return std::any{callable(ExtractArg<TArgs>(functionName, arguments, Indices)...)};
            }
        }

        std::string m_Name;
        std::string m_ReturnType;
        std::vector<NParameterInfo> m_Parameters;
        bool m_IsConst = false;
        bool m_IsStatic = false;
        Invoker m_Invoker;
    };
}
