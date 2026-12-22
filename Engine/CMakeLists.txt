project(Artnae)

set(ARTNAE_ENGINE_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Artnae)
set(ARTNAE_EXTERNAL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/External)

# Common target configuration for Artnae engine libraries. Dependencies are
# attached to the subsystem target that actually compiles against them instead
# of being exposed by one monolithic engine target.
function(artnae_configure_target target)
    target_compile_features(${target} PUBLIC cxx_std_20)
    target_include_directories(${target} PUBLIC ${ARTNAE_ENGINE_INCLUDE_DIR})

    if (WIN32)
        target_compile_definitions(${target} PRIVATE
            AN_PLATFORM_WINDOWS
            AN_BUILD_DLL
            _WINDLL
            _CRT_SECURE_NO_WARNINGS
        )
    elseif(UNIX)
        target_compile_definitions(${target} PRIVATE
            AN_PLATFORM_LINUX
        )
    endif()

    target_compile_definitions(${target} PRIVATE
        $<$<CONFIG:Debug>:AN_DEBUG>
        $<$<CONFIG:Release>:AN_RELEASE>
        $<$<CONFIG:RelWithDebInfo>:AN_RELEASE>
    )

    if (MSVC)
        target_compile_options(${target} PRIVATE /utf-8)
    endif()
endfunction()

function(artnae_enable_pch target)
    target_precompile_headers(${target} PRIVATE ${ARTNAE_ENGINE_INCLUDE_DIR}/PCH/pch.h)
endfunction()

### Third-party dependencies ###
# Only dependency targets that are actually required by a selected Artnae
# target are linked below; each subsystem owns the dependencies it uses.

# Logging is the only compiled spdlog implementation used by ArtnaeCore.
add_subdirectory(External/spdlog)

# SDL3 provides the native window, input, events, OpenGL context and dialogs.
# The engine does not use SDL audio, joystick, HID, camera, GPU/render, power,
# sensor, tray, notification, Vulkan or GLES subsystems.
set(SDL_SHARED OFF CACHE BOOL "Build SDL3 as a shared library" FORCE)
set(SDL_STATIC ON CACHE BOOL "Build SDL3 as a static library" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build the SDL3 test support library" FORCE)
set(SDL_TESTS OFF CACHE BOOL "Build SDL3 tests" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "Build SDL3 examples" FORCE)
set(SDL_X11_XSCRNSAVER OFF CACHE BOOL "Build SDL3 X11 screensaver support" FORCE)
set(SDL_X11_XTEST OFF CACHE BOOL "Build SDL3 X11 testing support" FORCE)
set(SDL_AUDIO OFF CACHE BOOL "Build SDL3 audio support" FORCE)
set(SDL_GPU OFF CACHE BOOL "Build SDL3 GPU support" FORCE)
set(SDL_RENDER OFF CACHE BOOL "Build SDL3 2D render support" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "Build SDL3 camera support" FORCE)
set(SDL_JOYSTICK OFF CACHE BOOL "Build SDL3 joystick support" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "Build SDL3 haptic support" FORCE)
set(SDL_HIDAPI OFF CACHE BOOL "Build SDL3 HIDAPI support" FORCE)
set(SDL_POWER OFF CACHE BOOL "Build SDL3 power support" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "Build SDL3 sensor support" FORCE)
set(SDL_TRAY OFF CACHE BOOL "Build SDL3 tray support" FORCE)
set(SDL_NOTIFICATION OFF CACHE BOOL "Build SDL3 notification support" FORCE)
set(SDL_OPENGLES OFF CACHE BOOL "Build SDL3 OpenGL ES support" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "Build SDL3 Vulkan support" FORCE)
add_subdirectory(External/SDL3)

# GLAD generates the OpenGL 3.3 core loader used by GraphicsDevice.
add_subdirectory(External/glad/cmake glad_cmake)
glad_add_library(glad_gl_core_33 STATIC REPRODUCIBLE API gl:core=3.3 EXTENSIONS NONE)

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

### Engine subsystems ###

# Header-only math and ECS utilities are exposed as usage requirements without
# turning any compiled subsystem into header-only code.
add_library(ArtnaeMath INTERFACE)
target_include_directories(ArtnaeMath INTERFACE
    ${ARTNAE_ENGINE_INCLUDE_DIR}
    ${ARTNAE_EXTERNAL_DIR}/GLM
)
target_compile_features(ArtnaeMath INTERFACE cxx_std_20)

# Core foundation: events, logging and memory management.
add_library(ArtnaeCore STATIC
    Artnae/Core/Events/Event.cpp
    Artnae/Core/Jobs/JobSystem.cpp
    Artnae/Core/Logging/Logger.cpp
    Artnae/Core/Memory/MemoryManager.cpp
)
artnae_configure_target(ArtnaeCore)
target_link_libraries(ArtnaeCore PRIVATE spdlog::spdlog)
if (UNIX)
    target_link_libraries(ArtnaeCore PUBLIC ${CMAKE_DL_LIBS})
endif()

# Input and window platform services.
add_library(ArtnaeInput STATIC
    Artnae/Input/Input.cpp
)
artnae_configure_target(ArtnaeInput)
target_link_libraries(ArtnaeInput PUBLIC ArtnaeCore)

add_library(ArtnaeWindow STATIC
    Artnae/Window/Window.cpp
)
artnae_configure_target(ArtnaeWindow)
target_link_libraries(ArtnaeWindow PUBLIC ArtnaeCore SDL3::SDL3)

# Application lifecycle composes window and input services.
add_library(ArtnaeApplication STATIC
    Artnae/Core/Application/Application.cpp
)
artnae_configure_target(ArtnaeApplication)
target_link_libraries(ArtnaeApplication PUBLIC ArtnaeCore ArtnaeInput ArtnaeWindow)

# Asset identity, database, importer and registry.
add_library(ArtnaeAssets STATIC
    Artnae/Assets/Asset.cpp
    Artnae/Assets/AssetCatalog.cpp
    Artnae/Assets/AssetDatabase.cpp
    Artnae/Assets/AssetHash.cpp
    Artnae/Assets/AssetImporter.cpp
    Artnae/Assets/AssetRegistry.cpp
)
artnae_configure_target(ArtnaeAssets)

# Project settings and lifecycle.
add_library(ArtnaeProject STATIC
    Artnae/Project/Project.cpp
    Artnae/Project/ProjectFile.cpp
    Artnae/Project/ProjectManager.cpp
)
artnae_configure_target(ArtnaeProject)
target_link_libraries(ArtnaeProject PUBLIC ArtnaeAssets)

# Scene, ECS components and component serialization.
add_library(ArtnaeScene STATIC
    Artnae/Scene/Scene.cpp
    Artnae/Scene/ComponentSerialization.cpp
)
artnae_configure_target(ArtnaeScene)
target_link_libraries(ArtnaeScene PUBLIC ArtnaeCore ArtnaeAssets ArtnaeMath)

# Reflection runtime support.
add_library(ArtnaeReflection STATIC
    Artnae/Reflection/Reflection.cpp
)
artnae_configure_target(ArtnaeReflection)

# Animation sampling, systems and CPU skinning.
add_library(ArtnaeAnimation STATIC
    Artnae/Animation/Skeleton.cpp
    Artnae/Animation/AnimationSampler.cpp
    Artnae/Animation/AnimationSystem.cpp
    Artnae/Animation/Skinning.cpp
)
artnae_configure_target(ArtnaeAnimation)
target_link_libraries(ArtnaeAnimation PUBLIC ArtnaeAssets ArtnaeCore ArtnaeMath ArtnaeScene)

# Deterministic CPU particle simulation and persistent emitter components.
add_library(ArtnaeParticles STATIC
    Artnae/Particles/ParticleSystem.cpp
)
artnae_configure_target(ArtnaeParticles)
target_link_libraries(ArtnaeParticles PUBLIC ArtnaeMath ArtnaeScene)

# Grid based navigation and authorable heightfield terrain data.
add_library(ArtnaeNavigation STATIC Artnae/Navigation/Navigation.cpp)
artnae_configure_target(ArtnaeNavigation)
target_link_libraries(ArtnaeNavigation PUBLIC ArtnaeMath ArtnaeScene)
add_library(ArtnaeTerrain STATIC Artnae/Terrain/Terrain.cpp)
artnae_configure_target(ArtnaeTerrain)
target_link_libraries(ArtnaeTerrain PUBLIC ArtnaeMath)

# Low-level OpenGL device.
add_library(ArtnaeGraphics STATIC
    Artnae/Graphics/GraphicsDevice.cpp
)
artnae_configure_target(ArtnaeGraphics)
target_link_libraries(ArtnaeGraphics PUBLIC ArtnaeMath ArtnaeWindow glad_gl_core_33)
if (WIN32)
    target_link_libraries(ArtnaeGraphics PUBLIC opengl32)
endif()

# Shared stb_image implementation used by Renderer and ResourceManager.
add_library(ArtnaeStbImage STATIC
    Artnae/Renderer/StbImage.cpp
)
artnae_configure_target(ArtnaeStbImage)
target_include_directories(ArtnaeStbImage PRIVATE ${ARTNAE_EXTERNAL_DIR}/stb)

# High-level renderer.
add_library(ArtnaeRenderer STATIC
    Artnae/Renderer/Renderer.cpp
)
artnae_configure_target(ArtnaeRenderer)
target_link_libraries(ArtnaeRenderer PUBLIC ArtnaeGraphics ArtnaeMath ArtnaeScene ArtnaeWindow)
target_link_libraries(ArtnaeRenderer PRIVATE ArtnaeStbImage)
target_include_directories(ArtnaeRenderer PRIVATE ${ARTNAE_EXTERNAL_DIR}/stb)

# Resource loading: Assimp model import, stb image decoding and WAV decoding.
add_library(ArtnaeResources STATIC
    Artnae/Resources/ModelLoader.cpp
    Artnae/Resources/ResourceManager.cpp
    Artnae/Resources/WavLoader.cpp
)
artnae_configure_target(ArtnaeResources)
target_link_libraries(ArtnaeResources PUBLIC ArtnaeAnimation ArtnaeAssets ArtnaeCore ArtnaeMath)
target_link_libraries(ArtnaeResources PRIVATE ArtnaeStbImage assimp::assimp)
target_include_directories(ArtnaeResources PRIVATE
    ${ARTNAE_EXTERNAL_DIR}/Assimp/include
    ${ARTNAE_EXTERNAL_DIR}/stb
)

# Bullet-backed physics.
add_library(ArtnaePhysics STATIC
    Artnae/Physics/PhysicsWorld.cpp
)
artnae_configure_target(ArtnaePhysics)
target_link_libraries(ArtnaePhysics PUBLIC ArtnaeScene)
target_link_libraries(ArtnaePhysics PRIVATE BulletDynamics BulletCollision LinearMath)
target_include_directories(ArtnaePhysics PRIVATE
    ${ARTNAE_EXTERNAL_DIR}/Bullet
    ${ARTNAE_EXTERNAL_DIR}/Bullet/src
)

# OpenAL-backed audio. Audio needs Resources for decoded clips.
add_library(ArtnaeAudio STATIC
    Artnae/Audio/AudioSystem.cpp
)
artnae_configure_target(ArtnaeAudio)
target_link_libraries(ArtnaeAudio PUBLIC ArtnaeResources ArtnaeScene)
target_link_libraries(ArtnaeAudio PRIVATE OpenAL::OpenAL)

# Build-time reflection metadata generation helpers.
add_library(ArtnaeScripting STATIC
    Artnae/Scripting/BuildSystem.cpp
    Artnae/Scripting/ScriptEngine.cpp
)
artnae_configure_target(ArtnaeScripting)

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
target_compile_features(ArtnaeImGui PUBLIC cxx_std_20)
target_include_directories(ArtnaeImGui PUBLIC ${ARTNAE_IMGUI_DIR})
target_link_libraries(ArtnaeImGui PUBLIC SDL3::SDL3)

add_library(ArtnaeUI STATIC Artnae/UI/ImGuiLayer.cpp)
artnae_configure_target(ArtnaeUI)
target_link_libraries(ArtnaeUI PUBLIC ArtnaeWindow ArtnaeImGui)

add_library(ArtnaeRuntime STATIC
    Artnae/Runtime/RuntimeApplication.cpp
    Artnae/Runtime/SceneRuntime.cpp
)
artnae_configure_target(ArtnaeRuntime)
target_link_libraries(ArtnaeRuntime PUBLIC
    ArtnaeAnimation
    ArtnaeApplication
    ArtnaeAssets
    ArtnaeAudio
    ArtnaeCore
    ArtnaeMath
    ArtnaeNavigation
    ArtnaePhysics
    ArtnaeParticles
    ArtnaeProject
    ArtnaeRenderer
    ArtnaeResources
    ArtnaeScene
    ArtnaeUI
)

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
    Artnae/Editor/ObjectCreationWindow.cpp
    Artnae/Editor/PrimitiveAssets.cpp
    Artnae/Editor/AssetsBrowserPanel.cpp
    Artnae/Editor/ConsolePanel.cpp
    Artnae/Editor/CodeEditorPanel.cpp
    Artnae/Editor/ProjectHub.cpp
    Artnae/Editor/ProjectSettingsPanel.cpp
    Artnae/Editor/AudioMixerPanel.cpp
    Artnae/Editor/ParticlePreviewPanel.cpp
    Artnae/Editor/NavigationPanel.cpp
    Artnae/Editor/TerrainPanel.cpp
)
artnae_configure_target(ArtnaeEditor)
# PCH is worthwhile for the larger editor translation-unit set. The small
# subsystem libraries avoid regenerating the same precompiled header per module.
artnae_enable_pch(ArtnaeEditor)
target_include_directories(ArtnaeEditor PRIVATE ${ARTNAE_EXTERNAL_DIR}/nanosvg)
target_link_libraries(ArtnaeEditor PUBLIC
    ArtnaeAssets
    ArtnaeCore
    ArtnaeMath
    ArtnaeNavigation
    ArtnaeProject
    ArtnaeRenderer
    ArtnaeRuntime
    ArtnaeTerrain
    ArtnaeScene
    ArtnaeScripting
    ArtnaeUI
)

# Monolithic compatibility target. It aggregates every non-UI/non-editor engine
# subsystem exactly as the original Artnae target did, while modular targets
# above can be selected individually for smaller builds.
add_library(Artnae STATIC
    Artnae/PCH/pch.cpp
)
artnae_configure_target(Artnae)
target_include_directories(Artnae PUBLIC
    ${ARTNAE_ENGINE_INCLUDE_DIR}
    ${ARTNAE_EXTERNAL_DIR}/Assimp/include
    ${ARTNAE_EXTERNAL_DIR}/Bullet
    ${ARTNAE_EXTERNAL_DIR}/Catch2
    ${ARTNAE_EXTERNAL_DIR}/glad/include
    ${ARTNAE_EXTERNAL_DIR}/GLM
    ${ARTNAE_EXTERNAL_DIR}/ImGui
    ${ARTNAE_EXTERNAL_DIR}/OpenALSoft
    ${ARTNAE_EXTERNAL_DIR}/SDL3/include
    ${ARTNAE_EXTERNAL_DIR}/spdlog/include
    ${ARTNAE_EXTERNAL_DIR}/stb
)
target_link_libraries(Artnae PUBLIC
    ArtnaeAnimation
    ArtnaeApplication
    ArtnaeAssets
    ArtnaeAudio
    ArtnaeCore
    ArtnaeGraphics
    ArtnaeInput
    ArtnaeMath
    ArtnaeNavigation
    ArtnaePhysics
    ArtnaeProject
    ArtnaeReflection
    ArtnaeRenderer
    ArtnaeResources
    ArtnaeScene
    ArtnaeTerrain
    ArtnaeScripting
    ArtnaeWindow
)
