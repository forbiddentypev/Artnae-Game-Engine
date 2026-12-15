project(Artnae)

set(ARTNAE_SOURCES
# PCH
    Artnae/PCH/pch.cpp
# Core
    Artnae/Core/Application/Application.cpp
    Artnae/Core/Logging/Logger.cpp
)

add_library(Artnae STATIC ${ARTNAE_SOURCES})

target_precompile_headers(Artnae PRIVATE
    Artnae/PCH/pch.h
)

# Include directories
target_include_directories(Artnae PUBLIC
    # Engine includes
    ${CMAKE_CURRENT_SOURCE_DIR}/Artnae

# Vendor includes
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Assimp/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Bullet
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Catch2
    ${CMAKE_CURRENT_SOURCE_DIR}/External/glad/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/GLM
    ${CMAKE_CURRENT_SOURCE_DIR}/External/ImGui
    ${CMAKE_CURRENT_SOURCE_DIR}/External/OpenALSoft
    ${CMAKE_CURRENT_SOURCE_DIR}/External/SDL3/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/spdlog/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/stb
)

### Progress and other requirments ###

add_subdirectory(External/spdlog)
target_link_libraries(Artnae PUBLIC spdlog::spdlog)

######################################


if (WIN32)

    target_link_libraries(Artnae PUBLIC opengl32)

    target_compile_definitions(Artnae PRIVATE
        AN_PLATFORM_WINDOWS
        AN_BUILD_DLL
        _WINDLL
        _CRT_SECURE_NO_WARNINGS
    )

elseif(UNIX)

    target_compile_definitions(Artnae PRIVATE
        AN_PLATFORM_LINUX
    )

endif()

# Config-specific definitions
target_compile_definitions(Artnae PRIVATE
    $<$<CONFIG:Debug>:AN_DEBUG>
    $<$<CONFIG:Release>:AN_RELEASE>
    $<$<CONFIG:RelWithDebInfo>:AN_RELEASE>
)

# MSVC UTF-8
if (MSVC)
    target_compile_options(Artnae PRIVATE /utf-8)
endif()
