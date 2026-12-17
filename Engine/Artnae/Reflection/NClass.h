#pragma once

#include "NFunction.h"
#include "NProperty.h"
#include "NType.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <typeindex>
#include <utility>
#include <vector>

namespace Artnae::Reflection
{
    class NObject;

    struct NMemberInfo
    {
        std::string Name;
        std::string TypeName;
        std::string Access = "private";
    };

    class NClass final : public NType
    {
    public:
        using Factory = std::function<std::unique_ptr<NObject>()>;

        NClass(
            std::string name,
            const NClass* base = nullptr,
            std::optional<std::type_index> nativeType = std::nullopt,
            Factory factory = {})
            : NType(NTypeKind::Class),
              m_Name(std::move(name)),
              m_Base(base),
              m_NativeType(nativeType),
              m_Factory(std::move(factory))
        {
        }

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const NClass* GetBase() const noexcept { return m_Base; }
        [[nodiscard]] const std::optional<std::type_index>& GetNativeType() const noexcept { return m_NativeType; }
        void SetBase(const NClass* base) noexcept { m_Base = base; }
        void SetNativeType(std::type_index nativeType) noexcept { m_NativeType = nativeType; }
        void SetFactory(Factory factory) { m_Factory = std::move(factory); }

        [[nodiscard]] bool CanConstruct() const noexcept { return static_cast<bool>(m_Factory); }
        [[nodiscard]] std::unique_ptr<NObject> CreateInstance() const
        {
            return m_Factory ? m_Factory() : nullptr;
        }

        [[nodiscard]] bool IsA(const NClass* type) const noexcept;
        void AddProperty(NProperty property) { m_Properties.push_back(std::move(property)); }
        void AddFunction(NFunction function) { m_Functions.push_back(std::move(function)); }
        void AddUnreflectedMember(NMemberInfo member) { m_UnreflectedMembers.push_back(std::move(member)); }

        [[nodiscard]] const std::vector<NProperty>& GetProperties() const noexcept { return m_Properties; }
        [[nodiscard]] const std::vector<NFunction>& GetFunctions() const noexcept { return m_Functions; }
        [[nodiscard]] const std::vector<NMemberInfo>& GetUnreflectedMembers() const noexcept
        {
            return m_UnreflectedMembers;
        }

        [[nodiscard]] const NProperty* FindProperty(std::string_view name) const noexcept;
        [[nodiscard]] const NFunction* FindFunction(std::string_view name) const noexcept;
        [[nodiscard]] const NMemberInfo* FindUnreflectedMember(std::string_view name) const noexcept;

    private:
        std::string m_Name;
        const NClass* m_Base = nullptr;
        std::optional<std::type_index> m_NativeType;
        Factory m_Factory;
        std::vector<NProperty> m_Properties;
        std::vector<NFunction> m_Functions;
        std::vector<NMemberInfo> m_UnreflectedMembers;
    };
}
