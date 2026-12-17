#include "NRegistry.h"
#include "NObject.h"

#include <atomic>
#include <utility>

namespace Artnae::Reflection
{
    namespace
    {
        std::atomic<NObjectId> NextObjectId{1};
    }

    NObject::NObject() noexcept : m_ObjectId(NextObjectId.fetch_add(1, std::memory_order_relaxed)) {}

    NObject::NObject(const NObject&) noexcept : m_ObjectId(NextObjectId.fetch_add(1, std::memory_order_relaxed)) {}

    NObject& NObject::operator=(const NObject&) noexcept
    {
        return *this;
    }

    NObject::NObject(NObject&&) noexcept : m_ObjectId(NextObjectId.fetch_add(1, std::memory_order_relaxed)) {}

    NObject& NObject::operator=(NObject&&) noexcept
    {
        return *this;
    }

    const NClass* NObject::GetNClass() const noexcept
    {
        return nullptr;
    }

    bool NObject::IsKindOf(const NClass* classDescriptor) const noexcept
    {
        if (!classDescriptor)
            return false;
        const NClass* current = GetNClass();
        return current && current->IsA(classDescriptor);
    }

    NRegistry& NRegistry::Get()
    {
        static NRegistry registry;
        return registry;
    }

    NClass* NRegistry::RegisterClass(std::unique_ptr<NClass> descriptor)
    {
        if (!descriptor)
            return nullptr;
        const std::string name = descriptor->GetName();
        if (m_Classes.contains(name))
            return m_Classes.at(name).get();
        NClass* result = descriptor.get();
        m_Classes.emplace(name, std::move(descriptor));
        return result;
    }

    bool NRegistry::RegisterStruct(std::unique_ptr<NStruct> descriptor)
    {
        if (!descriptor)
            return false;
        return m_Structs.emplace(descriptor->GetName(), std::move(descriptor)).second;
    }

    bool NRegistry::RegisterEnum(std::unique_ptr<NEnum> descriptor)
    {
        if (!descriptor)
            return false;
        return m_Enums.emplace(descriptor->GetName(), std::move(descriptor)).second;
    }

    NClass* NRegistry::FindClass(std::string_view name) noexcept
    {
        auto it = m_Classes.find(std::string{name});
        return it == m_Classes.end() ? nullptr : it->second.get();
    }

    const NClass* NRegistry::FindClass(std::string_view name) const noexcept
    {
        auto it = m_Classes.find(std::string{name});
        return it == m_Classes.end() ? nullptr : it->second.get();
    }

    const NStruct* NRegistry::FindStruct(std::string_view name) const noexcept
    {
        auto it = m_Structs.find(std::string{name});
        return it == m_Structs.end() ? nullptr : it->second.get();
    }

    const NEnum* NRegistry::FindEnum(std::string_view name) const noexcept
    {
        auto it = m_Enums.find(std::string{name});
        return it == m_Enums.end() ? nullptr : it->second.get();
    }

    void NRegistry::ClearForTests() noexcept
    {
        m_Classes.clear();
        m_Structs.clear();
        m_Enums.clear();
    }

    bool NClass::IsA(const NClass* type) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
            if (current == type)
                return true;
        return false;
    }

    const NProperty* NClass::FindProperty(std::string_view name) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
            for (const NProperty& property : current->m_Properties)
                if (property.GetName() == name)
                    return &property;
        return nullptr;
    }

    const NFunction* NClass::FindFunction(std::string_view name) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
            for (const NFunction& function : current->m_Functions)
                if (function.GetName() == name)
                    return &function;
        return nullptr;
    }
}
