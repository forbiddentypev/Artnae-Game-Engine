project(Sandbox)

set(SANDBOX_SOURCES
    src/SandboxApplication.cpp
    src/Main.cpp
)

add_executable(Sandbox ${SANDBOX_SOURCES})

target_include_directories(Sandbox PRIVATE
    ${CMAKE_SOURCE_DIR}/Engine
    ${CMAKE_SOURCE_DIR}/Engine/Mofai
)

target_precompile_headers(Sandbox PRIVATE
    ${CMAKE_SOURCE_DIR}/Engine/Mofai/PCH/pch.h
)

target_link_libraries(Sandbox PRIVATE MofaiEditor)

add_custom_command(TARGET Sandbox POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:Sandbox>/assets"
)

if (WIN32)
    target_compile_definitions(Sandbox PRIVATE MF_PLATFORM_WINDOWS)
endif()

target_compile_definitions(Sandbox PRIVATE
    $<$<CONFIG:Debug>:MF_DEBUG>
    $<$<CONFIG:Release>:MF_RELEASE>
    $<$<CONFIG:RelWithDebInfo>:MF_RELEASE>
)

if (MSVC)
    target_compile_options(Sandbox PRIVATE /utf-8)
endif()
