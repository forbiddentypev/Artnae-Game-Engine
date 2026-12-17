#pragma once

#include "NObject.h"

#include <type_traits>
#include <typeinfo>

#define ARTNAE_REFLECTION_CAT_IMPL(a, b) a##b
#define ARTNAE_REFLECTION_CAT(a, b) ARTNAE_REFLECTION_CAT_IMPL(a, b)

#ifdef ARTNAE_HEADER_TOOL

#define NCLASS(...) \
    public: \
        using NArtnaeReflectedBase = ::Artnae::Reflection::NObject; \
        __attribute__((annotate("artnae:class:" #__VA_ARGS__))) static void NArtnaeClassMarker_() {}

#define NPROPERTY(...) __attribute__((annotate("artnae:property:" #__VA_ARGS__)))
#define NFUNCTION(...) __attribute__((annotate("artnae:function:" #__VA_ARGS__)))
#define NSTRUCT(...) \
    static constexpr const char* ARTNAE_REFLECTION_CAT(NArtnaeStructMarker_, __COUNTER__) = "artnae:struct:" #__VA_ARGS__;
#define NENUM(...) \
    static constexpr const char* ARTNAE_REFLECTION_CAT(NArtnaeEnumMarker_, __COUNTER__) = "artnae:enum:" #__VA_ARGS__;

#else

#define NCLASS(...) \
    public: \
        friend struct ::Artnae::Reflection::Detail::NReflectionRegistrar; \
        using NArtnaeReflectedBase = ::Artnae::Reflection::NObject; \
        [[nodiscard]] const ::Artnae::Reflection::NClass* GetNClass() const noexcept override \
        { \
            using NArtnaeSelf = ::std::remove_cv_t<::std::remove_pointer_t<decltype(this)>>; \
            static_assert(::std::is_base_of_v<::Artnae::Reflection::NObject, NArtnaeSelf>, \
                "Classes using NCLASS() must inherit from Artnae::Reflection::NObject."); \
            return ::Artnae::Reflection::Detail::FindClassByType(typeid(NArtnaeSelf)); \
        }

#define NPROPERTY(...)
#define NFUNCTION(...)
#define NSTRUCT(...)
#define NENUM(...)

#endif
