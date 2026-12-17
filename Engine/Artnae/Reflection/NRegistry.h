#pragma once

#include "NClass.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace Artnae::Reflection
{
    class NStruct
    {
    public:
        explicit NStruct(std::string name) : m_Name(std::move(name)) {}
        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
    private:
        std::string m_Name;
    };

    class NEnum
    {
    public:
        explicit NEnum(std::string name) : m_Name(std::move(name)) {}
        [[nodiscard]] const std::string& GetName() const noexcept { return m_Name; }
    private:
        std::string m_Name;
    };

    class NRegistry
    {
    public:
        [[nodiscard]] static NRegistry& Get();

        [[nodiscard]] NClass* RegisterClass(std::unique_ptr<NClass> descriptor);
        [[nodiscard]] bool RegisterStruct(std::unique_ptr<NStruct> descriptor);
        [[nodiscard]] bool RegisterEnum(std::unique_ptr<NEnum> descriptor);

        [[nodiscard]] NClass* FindClass(std::string_view name) noexcept;
        [[nodiscard]] const NClass* FindClass(std::string_view name) const noexcept;
        [[nodiscard]] const NStruct* FindStruct(std::string_view name) const noexcept;
        [[nodiscard]] const NEnum* FindEnum(std::string_view name) const noexcept;

        void ClearForTests() noexcept;

    private:
        std::unordered_map<std::string, std::unique_ptr<NClass>> m_Classes;
        std::unordered_map<std::string, std::unique_ptr<NStruct>> m_Structs;
        std::unordered_map<std::string, std::unique_ptr<NEnum>> m_Enums;
    };
}
