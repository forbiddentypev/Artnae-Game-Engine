project(Artnae)

set(ARTNAE_SOURCES
# PCH
    Artnae/PCH/pch.cpp
# Assets
    Artnae/Assets/Asset.cpp
    Artnae/Assets/AssetCatalog.cpp
    Artnae/Assets/AssetDatabase.cpp
    Artnae/Assets/AssetHash.cpp
    Artnae/Assets/AssetImporter.cpp
    Artnae/Assets/AssetRegistry.cpp
# Project
    Artnae/Project/Project.cpp
    Artnae/Project/ProjectFile.cpp
    Artnae/Project/ProjectManager.cpp
# Core
    Artnae/Core/Application/Application.cpp
    Artnae/Core/Events/Event.cpp
    Artnae/Core/Logging/Logger.cpp
    Artnae/Core/Memory/MemoryManager.cpp
    Artnae/Input/Input.cpp
    Artnae/Graphics/GraphicsDevice.cpp
    Artnae/Renderer/Renderer.cpp
    Artnae/Renderer/StbImage.cpp
    Artnae/Scene/Scene.cpp
    Artnae/Scene/ComponentSerialization.cpp
    Artnae/Animation/Skeleton.cpp
    Artnae/Animation/AnimationSampler.cpp
    Artnae/Animation/AnimationSystem.cpp
    Artnae/Animation/Skinning.cpp
    Artnae/Resources/ResourceManager.cpp
    Artnae/Resources/ModelLoader.cpp
    Artnae/Resources/WavLoader.cpp
    Artnae/Physics/PhysicsWorld.cpp
    Artnae/Audio/AudioSystem.cpp
    Artnae/Reflection/Reflection.cpp
    Artnae/Scripting/BuildSystem.cpp
    Artnae/Scripting/ScriptEngine.cpp
    Artnae/Window/Window.cpp
)

add_library(Artnae STATIC ${ARTNAE_SOURCES})
target_compile_features(Artnae PUBLIC cxx_std_20)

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

set(SDL_SHARED OFF CACHE BOOL "Build SDL3 as a shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL3 as a static library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build the SDL3 test support library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Build SDL3 tests" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "Build SDL3 examples" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "Build SDL3 X11 screensaver support" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "Build SDL3 X11 testing support" FORCE)
add_subdirectory(External/SDL3)
target_link_libraries(Artnae PUBLIC SDL3::SDL3)

add_subdirectory(External/glad/cmake glad_cmake)
glad_add_library(glad_gl_core_33 STATIC REPRODUCIBLE API gl:core=3.3 EXTENSIONS NONE)
target_link_libraries(Artnae PUBLIC glad_gl_core_33)

# Build only the vendor libraries used by the runtime. Keep their options local
# so their defaults do not change the rest of the workspace.
function(artnae_runtime_dependencies)
    set(BUILD_SHARED_LIBS OFF)
    set(ASSIMP_BUILD_TESTS OFF)
    set(ASSIMP_BUILD_SAMPLES OFF)
    set(ASSIMP_BUILD_ASSIMP_TOOLS OFF)
    set(ASSIMP_INSTALL OFF)
    set(ASSIMP_WARNINGS_AS_ERRORS OFF)
    set(ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT OFF)
    set(ASSIMP_BUILD_OBJ_IMPORTER ON)
    set(ASSIMP_BUILD_GLTF_IMPORTER ON)
    set(ASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT OFF)
    set(ASSIMP_BUILD_DRACO OFF)
    add_subdirectory(External/Assimp EXCLUDE_FROM_ALL)

    set(BULLET_PHYSICS_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/External/Bullet)
    set(BULLET_VERSION 3.25)
    set(INSTALL_LIBS OFF)
    add_subdirectory(External/Bullet/src/LinearMath EXCLUDE_FROM_ALL)
    add_subdirectory(External/Bullet/src/BulletCollision EXCLUDE_FROM_ALL)
    add_subdirectory(External/Bullet/src/BulletDynamics EXCLUDE_FROM_ALL)

    set(LIBTYPE STATIC)
    set(ALSOFT_ENABLE_MODULES OFF)
    set(ALSOFT_EXAMPLES OFF)
    set(ALSOFT_UTILS OFF)
    set(ALSOFT_INSTALL OFF)
    set(ALSOFT_TESTS OFF)
    add_subdirectory(External/OpenALSoft EXCLUDE_FROM_ALL)
endfunction()
artnae_runtime_dependencies()
target_include_directories(Artnae PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/External/Bullet/src)
target_link_libraries(Artnae PUBLIC assimp::assimp BulletDynamics BulletCollision LinearMath OpenAL::OpenAL)

######################################

# ImGui docking and the Engine-owned UI integration layer.
set(ARTNAE_IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/External/ImGui)
add_library(ArtnaeImGui STATIC
    ${ARTNAE_IMGUI_DIR}/imgui.cpp
    ${ARTNAE_IMGUI_DIR}/imgui_draw.cpp
    ${ARTNAE_IMGUI_DIR}/imgui_tables.cpp
    ${ARTNAE_IMGUI_DIR}/imgui_widgets.cpp
    ${ARTNAE_IMGUI_DIR}/backends/imgui_impl_sdl3.cpp
    ${ARTNAE_IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(ArtnaeImGui PUBLIC ${ARTNAE_IMGUI_DIR})
target_link_libraries(ArtnaeImGui PUBLIC SDL3::SDL3)

add_library(ArtnaeUI STATIC Artnae/UI/ImGuiLayer.cpp)
target_include_directories(ArtnaeUI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Artnae)
target_precompile_headers(ArtnaeUI PRIVATE Artnae/PCH/pch.h)
target_link_libraries(ArtnaeUI PUBLIC Artnae ArtnaeImGui)

add_library(ArtnaeRuntime STATIC
    Artnae/Runtime/RuntimeApplication.cpp
    Artnae/Runtime/SceneRuntime.cpp
)
target_include_directories(ArtnaeRuntime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Artnae)
target_precompile_headers(ArtnaeRuntime PRIVATE Artnae/PCH/pch.h)
target_link_libraries(ArtnaeRuntime PUBLIC ArtnaeUI)

set(ARTNAE_EDITOR_ICON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Artnae/Editor/Icons)
set(ARTNAE_EDITOR_ICON_FILES
    ${ARTNAE_EDITOR_ICON_DIR}/Audio.svg
    ${ARTNAE_EDITOR_ICON_DIR}/CodeFolder.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Folder.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Material.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Mesh.svg
    ${ARTNAE_EDITOR_ICON_DIR}/OpenFolder.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Script.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Shader.svg
    ${ARTNAE_EDITOR_ICON_DIR}/Texture.svg
)
set(ARTNAE_EDITOR_ICON_SOURCE ${CMAKE_CURRENT_BINARY_DIR}/generated/EditorIconsGenerated.cpp)
add_custom_command(
    OUTPUT ${ARTNAE_EDITOR_ICON_SOURCE}
    COMMAND ${CMAKE_COMMAND}
        -DICON_DIR=${ARTNAE_EDITOR_ICON_DIR}
        -DOUTPUT=${ARTNAE_EDITOR_ICON_SOURCE}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedEditorIcons.cmake
    DEPENDS ${ARTNAE_EDITOR_ICON_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedEditorIcons.cmake
    VERBATIM
)

add_library(ArtnaeEditor STATIC
    Artnae/Editor/TransformGizmo.cpp
    Artnae/Editor/ViewportPicking.cpp
    Artnae/Editor/TransformMath.cpp
    Artnae/Editor/ArtnaeTheme.cpp
    Artnae/Editor/AssetBrowserModel.cpp
    Artnae/Editor/AssetIconCache.cpp
    Artnae/Editor/Editor.cpp
    Artnae/Editor/EditorCamera.cpp
    ${ARTNAE_EDITOR_ICON_SOURCE}
    Artnae/Editor/GamePanel.cpp
    Artnae/Editor/AssetTreePanel.cpp
    Artnae/Editor/ViewportController.cpp
    Artnae/Editor/ViewportPanel.cpp
    Artnae/Editor/ViewportRenderer.cpp
    Artnae/Editor/SceneHierarchyPanel.cpp
    Artnae/Editor/InspectorPanel.cpp
    Artnae/Editor/AssetsBrowserPanel.cpp
    Artnae/Editor/ConsolePanel.cpp
    Artnae/Editor/CodeEditorPanel.cpp
    Artnae/Editor/ProjectHub.cpp
    Artnae/Editor/ProjectSettingsPanel.cpp
)
target_include_directories(ArtnaeEditor PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Artnae)
target_include_directories(ArtnaeEditor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/External/nanosvg)
target_precompile_headers(ArtnaeEditor PRIVATE Artnae/PCH/pch.h)
target_link_libraries(ArtnaeEditor PUBLIC ArtnaeRuntime)


if (WIN32)

    target_link_libraries(Artnae PUBLIC opengl32)

    target_compile_definitions(Artnae PRIVATE
        AN_PLATFORM_WINDOWS
        AN_BUILD_DLL
        _WINDLL
        _CRT_SECURE_NO_WARNINGS
    )

elseif(UNIX)
    target_link_libraries(Artnae PUBLIC ${CMAKE_DL_LIBS})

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
