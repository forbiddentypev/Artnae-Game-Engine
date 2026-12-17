#pragma once

#include "NType.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <typeinfo>

namespace Artnae::Reflection
{
    class NClass;

    namespace Detail
    {
        struct NReflectionRegistrar
        {
            template<typename Tag>
            static void Register();
        };
        [[nodiscard]] const NClass* FindClassByType(const std::type_info& type) noexcept;
        [[nodiscard]] const NClass* FindClassByName(std::string_view name) noexcept;
    }

    using NObjectId = std::uint64_t;

    class NObject
    {
    public:
        NObject() noexcept;
        virtual ~NObject() = default;
        NObject(const NObject&) noexcept;
        NObject& operator=(const NObject&) noexcept;
        NObject(NObject&&) noexcept;
        NObject& operator=(NObject&&) noexcept;

        [[nodiscard]] virtual const NClass* GetNClass() const noexcept;
        [[nodiscard]] NObjectId GetNObjectId() const noexcept { return m_ObjectId; }
        [[nodiscard]] bool IsKindOf(const NClass* classDescriptor) const noexcept;
        [[nodiscard]] bool IsKindOf(std::string_view className) const noexcept;

        template<typename T>
        [[nodiscard]] bool IsA() const noexcept
        {
            return IsKindOf(Detail::FindClassByType(typeid(T)));
        }

    private:
        NObjectId m_ObjectId = 0;
    };
}
