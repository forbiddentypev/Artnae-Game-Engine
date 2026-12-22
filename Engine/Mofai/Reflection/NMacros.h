#pragma once

#include "NObject.h"

#include <type_traits>
#include <typeinfo>

#define MF_REFLECTION_CAT_IMPL(a, b) a##b
#define MF_REFLECTION_CAT(a, b) MF_REFLECTION_CAT_IMPL(a, b)

#ifdef MF_HEADER_TOOL

#define NCLASS(...) \
    public: \
        using NMofaiReflectedBase = ::Mofai::Reflection::NObject; \
        __attribute__((annotate("mofai:class:" #__VA_ARGS__))) static void NMofaiClassMarker_() {}

#define NPROPERTY(...) __attribute__((annotate("mofai:property:" #__VA_ARGS__)))
#define NFUNCTION(...) __attribute__((annotate("mofai:function:" #__VA_ARGS__)))
#define NSTRUCT(...) \
    static constexpr const char* MF_REFLECTION_CAT(NMofaiStructMarker_, __COUNTER__) = "mofai:struct:" #__VA_ARGS__;
#define NENUM(...) \
    static constexpr const char* MF_REFLECTION_CAT(NMofaiEnumMarker_, __COUNTER__) = "mofai:enum:" #__VA_ARGS__;

#else

#define NCLASS(...) \
    public: \
        friend struct ::Mofai::Reflection::Detail::NReflectionRegistrar; \
        using NMofaiReflectedBase = ::Mofai::Reflection::NObject; \
        [[nodiscard]] const ::Mofai::Reflection::NClass* GetNClass() const noexcept override \
        { \
            using NMofaiSelf = ::std::remove_cv_t<::std::remove_pointer_t<decltype(this)>>; \
            static_assert(::std::is_base_of_v<::Mofai::Reflection::NObject, NMofaiSelf>, \
                "Classes using NCLASS() must inherit from Mofai::Reflection::NObject."); \
            return ::Mofai::Reflection::Detail::FindClassByType(typeid(NMofaiSelf)); \
        }

#define NPROPERTY(...)
#define NFUNCTION(...)
#define NSTRUCT(...)
#define NENUM(...)

#endif
