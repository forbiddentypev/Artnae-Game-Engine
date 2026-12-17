#pragma once

#include "NClass.h"
#include "NType.h"

#include <any>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Artnae::Reflection
{
    class NStructField final : public NType
    {
    public:
        using Getter = std::function<std::any(const std::any&)>;
        using Setter = std::function<bool(std::any&, const std::any&)>;

        NStructField(std::string name, std::string typeName, Getter getter = {}, Setter setter = {})
            : NType(NTypeKind::Property),
              m_Name(std::move(name)),
              m_TypeName(std::move(typeName)),
              m_Getter(std::move(getter)),
              m_Setter(std::move(setter))
        {
        }

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetTypeName() const noexcept { return m_TypeName; }
        [[nodiscard]] bool IsReadable() const noexcept { return static_cast<bool>(m_Getter); }
        [[nodiscard]] bool IsWritable() const noexcept { return static_cast<bool>(m_Setter); }

        [[nodiscard]] std::any Get(const std::any& owner) const
        {
            if (!m_Getter)
                throw std::bad_function_call{};
            return m_Getter(owner);
        }

        [[nodiscard]] bool Set(std::any& owner, const std::any& value) const
        {
            return m_Setter ? m_Setter(owner, value) : false;
        }

        template<typename T, typename Owner>
        [[nodiscard]] static NStructField FromMember(
            std::string name,
            T Owner::* member,
            std::string declaredTypeName = {})
        {
            Getter getter;
            if constexpr (std::is_copy_constructible_v<T>)
            {
                getter = [member](const std::any& owner) -> std::any {
                    const auto* typed = std::any_cast<Owner>(&owner);
                    if (!typed)
                        return {};
                    return std::any{typed->*member};
                };
            }

            Setter setter;
            if constexpr (!std::is_const_v<T> && std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>)
            {
                setter = [member](std::any& owner, const std::any& value) -> bool {
                    auto* typed = std::any_cast<Owner>(&owner);
                    if (!typed || !value.has_value())
                        return false;
                    const auto* typedValue = std::any_cast<T>(&value);
                    if (!typedValue)
                        return false;
                    typed->*member = *typedValue;
                    return true;
                };
            }

            std::string typeName = declaredTypeName.empty()
                ? NNormalizeTypeName(NTypeNameOf<T>())
                : NNormalizeTypeName(declaredTypeName);

            return NStructField{std::move(name), std::move(typeName), std::move(getter), std::move(setter)};
        }

    private:
        std::string m_Name;
        std::string m_TypeName;
        Getter m_Getter;
        Setter m_Setter;
    };

    class NStruct final : public NType
    {
    public:
        explicit NStruct(std::string name)
            : NType(NTypeKind::Struct), m_Name(std::move(name)) {}

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        void AddField(NStructField field) { m_Fields.push_back(std::move(field)); }
        [[nodiscard]] const std::vector<NStructField>& GetFields() const noexcept { return m_Fields; }
        [[nodiscard]] const NStructField* FindField(std::string_view name) const noexcept;

    private:
        std::string m_Name;
        std::vector<NStructField> m_Fields;
    };

    struct NEnumEntry
    {
        std::string Name;
        std::int64_t Value = 0;
    };

    class NEnum final : public NType
    {
    public:
        explicit NEnum(std::string name, std::string underlyingTypeName = "int")
            : NType(NTypeKind::Enum),
              m_Name(std::move(name)),
              m_UnderlyingTypeName(std::move(underlyingTypeName))
        {
        }

        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
        [[nodiscard]] const std::string& GetUnderlyingTypeName() const noexcept { return m_UnderlyingTypeName; }
        void AddEntry(std::string name, std::int64_t value)
        {
            m_Entries.push_back(NEnumEntry{std::move(name), value});
        }
        [[nodiscard]] const std::vector<NEnumEntry>& GetEntries() const noexcept { return m_Entries; }
        [[nodiscard]] std::optional<std::int64_t> FindValue(std::string_view name) const noexcept;
        [[nodiscard]] std::string_view FindName(std::int64_t value) const noexcept;

    private:
        std::string m_Name;
        std::string m_UnderlyingTypeName;
        std::vector<NEnumEntry> m_Entries;
    };

    class NRegistry
    {
    public:
        [[nodiscard]] static NRegistry& Get();

        [[nodiscard]] NClass* RegisterClass(std::unique_ptr<NClass> descriptor);
        [[nodiscard]] bool RegisterStruct(std::unique_ptr<NStruct> descriptor);
        [[nodiscard]] bool RegisterEnum(std::unique_ptr<NEnum> descriptor);

        template<typename T>
        [[nodiscard]] NClass* RegisterClass(std::string name, const NClass* base = nullptr)
        {
            static_assert(std::is_base_of_v<NObject, T>,
                "Registered classes must inherit from Artnae::Reflection::NObject");
            NClass::Factory factory;
            if constexpr (std::is_default_constructible_v<T> && !std::is_abstract_v<T>)
            {
                factory = []() -> std::unique_ptr<NObject> {
                    return std::make_unique<T>();
                };
            }
            return RegisterClass(std::make_unique<NClass>(
                std::move(name), base, std::type_index(typeid(T)), std::move(factory)));
        }

        [[nodiscard]] NClass* FindClass(std::string_view name) noexcept;
        [[nodiscard]] const NClass* FindClass(std::string_view name) const noexcept;
        [[nodiscard]] const NClass* FindClassByType(const std::type_info& type) const noexcept;

        template<typename T>
        [[nodiscard]] const NClass* FindClass() const noexcept
        {
            return FindClassByType(typeid(T));
        }

        [[nodiscard]] const NStruct* FindStruct(std::string_view name) const noexcept;
        [[nodiscard]] const NEnum* FindEnum(std::string_view name) const noexcept;

        [[nodiscard]] std::vector<const NClass*> GetAllClasses() const;
        [[nodiscard]] std::vector<const NStruct*> GetAllStructs() const;
        [[nodiscard]] std::vector<const NEnum*> GetAllEnums() const;

        void ClearForTests() noexcept;

    private:
        NRegistry();
        mutable std::shared_mutex m_Mutex;
        std::unordered_map<std::string, std::unique_ptr<NClass>> m_Classes;
        std::unordered_map<std::type_index, NClass*> m_ClassesByType;
        std::unordered_map<std::string, std::unique_ptr<NStruct>> m_Structs;
        std::unordered_map<std::string, std::unique_ptr<NEnum>> m_Enums;
    };
}
