#include "NRegistry.h"
#include "NObject.h"

#include <atomic>
#include <mutex>
#include <utility>

namespace Artnae::Reflection
{
    namespace
    {
        std::atomic<NObjectId> NextObjectId{1};
    }

    namespace Detail
    {
        const NClass* FindClassByType(const std::type_info& type) noexcept
        {
            return NRegistry::Get().FindClassByType(type);
        }

        const NClass* FindClassByName(std::string_view name) noexcept
        {
            return NRegistry::Get().FindClass(name);
        }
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
        return Detail::FindClassByType(typeid(NObject));
    }

    bool NObject::IsKindOf(const NClass* classDescriptor) const noexcept
    {
        if (!classDescriptor)
            return false;
        const NClass* current = GetNClass();
        return current && current->IsA(classDescriptor);
    }

    bool NObject::IsKindOf(std::string_view className) const noexcept
    {
        return IsKindOf(Detail::FindClassByName(className));
    }

    const NStructField* NStruct::FindField(std::string_view name) const noexcept
    {
        for (const NStructField& field : m_Fields)
        {
            if (field.GetName() == name)
                return &field;
        }
        return nullptr;
    }

    std::optional<std::int64_t> NEnum::FindValue(std::string_view name) const noexcept
    {
        for (const NEnumEntry& entry : m_Entries)
        {
            if (entry.Name == name)
                return entry.Value;
        }
        return std::nullopt;
    }

    std::string_view NEnum::FindName(std::int64_t value) const noexcept
    {
        for (const NEnumEntry& entry : m_Entries)
        {
            if (entry.Value == value)
                return entry.Name;
        }
        return {};
    }

    NRegistry::NRegistry()
    {
        auto rootClass = std::make_unique<NClass>(
            "Artnae::Reflection::NObject",
            nullptr,
            std::type_index(typeid(NObject)));
        (void)RegisterClass(std::move(rootClass));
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
        std::unique_lock lock(m_Mutex);
        const std::string name = descriptor->GetName();
        if (auto it = m_Classes.find(name); it != m_Classes.end())
        {
            if (descriptor->GetNativeType().has_value() && !it->second->GetNativeType().has_value())
            {
                it->second->SetNativeType(*descriptor->GetNativeType());
                m_ClassesByType[*descriptor->GetNativeType()] = it->second.get();
            }
            return it->second.get();
        }
        NClass* result = descriptor.get();
        if (result->GetNativeType().has_value())
            m_ClassesByType.emplace(*result->GetNativeType(), result);
        m_Classes.emplace(name, std::move(descriptor));
        return result;
    }

    bool NRegistry::RegisterStruct(std::unique_ptr<NStruct> descriptor)
    {
        if (!descriptor)
            return false;
        std::unique_lock lock(m_Mutex);
        return m_Structs.emplace(descriptor->GetName(), std::move(descriptor)).second;
    }

    bool NRegistry::RegisterEnum(std::unique_ptr<NEnum> descriptor)
    {
        if (!descriptor)
            return false;
        std::unique_lock lock(m_Mutex);
        return m_Enums.emplace(descriptor->GetName(), std::move(descriptor)).second;
    }

    NClass* NRegistry::FindClass(std::string_view name) noexcept
    {
        std::shared_lock lock(m_Mutex);
        auto it = m_Classes.find(std::string{name});
        return it == m_Classes.end() ? nullptr : it->second.get();
    }

    const NClass* NRegistry::FindClass(std::string_view name) const noexcept
    {
        std::shared_lock lock(m_Mutex);
        auto it = m_Classes.find(std::string{name});
        return it == m_Classes.end() ? nullptr : it->second.get();
    }

    const NClass* NRegistry::FindClassByType(const std::type_info& type) const noexcept
    {
        std::shared_lock lock(m_Mutex);
        auto it = m_ClassesByType.find(std::type_index(type));
        return it == m_ClassesByType.end() ? nullptr : it->second;
    }

    const NStruct* NRegistry::FindStruct(std::string_view name) const noexcept
    {
        std::shared_lock lock(m_Mutex);
        auto it = m_Structs.find(std::string{name});
        return it == m_Structs.end() ? nullptr : it->second.get();
    }

    const NEnum* NRegistry::FindEnum(std::string_view name) const noexcept
    {
        std::shared_lock lock(m_Mutex);
        auto it = m_Enums.find(std::string{name});
        return it == m_Enums.end() ? nullptr : it->second.get();
    }

    std::vector<const NClass*> NRegistry::GetAllClasses() const
    {
        std::shared_lock lock(m_Mutex);
        std::vector<const NClass*> result;
        result.reserve(m_Classes.size());
        for (const auto& [name, descriptor] : m_Classes)
            result.push_back(descriptor.get());
        return result;
    }

    std::vector<const NStruct*> NRegistry::GetAllStructs() const
    {
        std::shared_lock lock(m_Mutex);
        std::vector<const NStruct*> result;
        result.reserve(m_Structs.size());
        for (const auto& [name, descriptor] : m_Structs)
            result.push_back(descriptor.get());
        return result;
    }

    std::vector<const NEnum*> NRegistry::GetAllEnums() const
    {
        std::shared_lock lock(m_Mutex);
        std::vector<const NEnum*> result;
        result.reserve(m_Enums.size());
        for (const auto& [name, descriptor] : m_Enums)
            result.push_back(descriptor.get());
        return result;
    }

    void NRegistry::ClearForTests() noexcept
    {
        std::unique_lock lock(m_Mutex);
        m_Classes.clear();
        m_ClassesByType.clear();
        m_Structs.clear();
        m_Enums.clear();
    }

    bool NClass::IsA(const NClass* type) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
        {
            if (current == type)
                return true;
        }
        return false;
    }

    const NProperty* NClass::FindProperty(std::string_view name) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
        {
            for (const NProperty& property : current->m_Properties)
            {
                if (property.GetName() == name)
                    return &property;
            }
        }
        return nullptr;
    }

    const NFunction* NClass::FindFunction(std::string_view name) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
        {
            for (const NFunction& function : current->m_Functions)
            {
                if (function.GetName() == name)
                    return &function;
            }
        }
        return nullptr;
    }

    const NMemberInfo* NClass::FindUnreflectedMember(std::string_view name) const noexcept
    {
        for (const NClass* current = this; current; current = current->GetBase())
        {
            for (const NMemberInfo& member : current->m_UnreflectedMembers)
            {
                if (member.Name == name)
                    return &member;
            }
        }
        return nullptr;
    }
}
