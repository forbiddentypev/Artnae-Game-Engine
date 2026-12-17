#pragma once

#include "NType.h"

#include <cstdint>
#include <cstddef>

namespace Artnae::Reflection
{
    class NClass;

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

    private:
        NObjectId m_ObjectId = 0;
    };
}
