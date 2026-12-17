project(Sandbox)

set(SANDBOX_SOURCES
    src/SandboxApplication.cpp
    src/Main.cpp
)

add_executable(Sandbox ${SANDBOX_SOURCES})

target_include_directories(Sandbox PRIVATE
    ${CMAKE_SOURCE_DIR}/Engine
    ${CMAKE_SOURCE_DIR}/Engine/Artnae
)

target_precompile_headers(Sandbox PRIVATE
    ${CMAKE_SOURCE_DIR}/Engine/Artnae/PCH/pch.h
)

target_link_libraries(Sandbox PRIVATE ArtnaeEditor)

target_compile_definitions(Sandbox PRIVATE
    "ARTNAE_SANDBOX_ASSET_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\""
)

add_custom_command(TARGET Sandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:Sandbox>/assets"
)

if (WIN32)
    target_compile_definitions(Sandbox PRIVATE AN_PLATFORM_WINDOWS)
endif()

target_compile_definitions(Sandbox PRIVATE
    $<$<CONFIG:Debug>:AN_DEBUG>
    $<$<CONFIG:Release>:AN_RELEASE>
    $<$<CONFIG:RelWithDebInfo>:AN_RELEASE>
)

if (MSVC)
    target_compile_options(Sandbox PRIVATE /utf-8)
endif()
