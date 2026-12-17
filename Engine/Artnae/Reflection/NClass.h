#pragma once

#include "NType.h"
#include "NProperty.h"
#include "NFunction.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Artnae::Reflection
{
    class NObject;

    class NClass : public NType
    {
    public:
        NClass(std::string name, const NClass* base = nullptr)
            : NType(NTypeKind::Class), m_Name(std::move(name)), m_Base(base) {}

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const NClass* GetBase() const noexcept { return m_Base; }
        [[nodiscard]] bool IsA(const NClass* type) const noexcept;
        void AddProperty(NProperty property) { m_Properties.push_back(std::move(property)); }
        void AddFunction(NFunction function) { m_Functions.push_back(std::move(function)); }

        [[nodiscard]] const std::vector<NProperty>& GetProperties() const noexcept { return m_Properties; }
        [[nodiscard]] const std::vector<NFunction>& GetFunctions() const noexcept { return m_Functions; }
        [[nodiscard]] const NProperty* FindProperty(std::string_view name) const noexcept;
        [[nodiscard]] const NFunction* FindFunction(std::string_view name) const noexcept;

    private:
        std::string m_Name;
        const NClass* m_Base;
        std::vector<NProperty> m_Properties;
        std::vector<NFunction> m_Functions;
    };
}
