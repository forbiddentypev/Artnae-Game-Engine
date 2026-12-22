add_executable(ArtnaeTests
    AssetCatalogTests.cpp
    AssetDatabaseTests.cpp
    AssetRegistryTests.cpp
    CoreTests.cpp
    ECSTests.cpp
    MathTests.cpp
    NavigationTests.cpp
    ParticleTests.cpp
    ProjectFileTests.cpp
    ProjectManagerTests.cpp
    RendererTests.cpp
    SceneTests.cpp
    TerrainTests.cpp
    SceneSerializationTests.cpp
    ReflectionTests.cpp
)

if(ARTNAE_CLANG_EXECUTABLE)
    artnae_generate_reflection(ArtnaeTests HEADERS ReflectedFixture.h)
    target_compile_definitions(ArtnaeTests PRIVATE ARTNAE_HAS_GENERATED_REFLECTION=1)
endif()

target_link_libraries(ArtnaeTests PRIVATE
    ArtnaeAssets
    ArtnaeCore
    ArtnaeMath
    ArtnaeNavigation
    ArtnaeParticles
    ArtnaeProject
    ArtnaeReflection
    ArtnaeRenderer
    ArtnaeScene
    ArtnaeScripting
    ArtnaeTerrain
    Catch2::Catch2WithMain
)
target_include_directories(ArtnaeTests PRIVATE
    ${CMAKE_SOURCE_DIR}/Engine/Artnae
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(ArtnaeTests PRIVATE
    "ARTNAE_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\""
    "ARTNAE_HEADER_TOOL_EXE=\"$<TARGET_FILE:ArtnaeHeaderTool>\""
)
add_test(NAME ArtnaeTests COMMAND ArtnaeTests)

add_executable(ArtnaeEditorTests EditorTests.cpp TransformMathTests.cpp ViewportPickingTests.cpp TransformGizmoTests.cpp)
target_link_libraries(ArtnaeEditorTests PRIVATE ArtnaeEditor Catch2::Catch2WithMain)
target_include_directories(ArtnaeEditorTests PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Artnae)
add_test(NAME ArtnaeEditorTests COMMAND ArtnaeEditorTests)

add_executable(ArtnaeGraphicsTests GraphicsTests.cpp GizmoGraphicsTests.cpp LightingGraphicsTests.cpp)
target_link_libraries(ArtnaeGraphicsTests PRIVATE ArtnaeEditor Catch2::Catch2WithMain)
target_include_directories(ArtnaeGraphicsTests PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Artnae)
target_compile_definitions(ArtnaeGraphicsTests PRIVATE
    "ARTNAE_TEST_ASSET_DIR=\"${CMAKE_SOURCE_DIR}/Sandbox/assets\""
    "ARTNAE_TEST_DEMO_DIR=\"${CMAKE_SOURCE_DIR}/Games/OrbitDemo/Project\""
)

add_test(NAME ArtnaeGraphicsTests COMMAND ArtnaeGraphicsTests)
set_tests_properties(ArtnaeGraphicsTests PROPERTIES SKIP_RETURN_CODE 4)

add_executable(ArtnaeRuntimeTests RuntimeTests.cpp)
target_link_libraries(ArtnaeRuntimeTests PRIVATE ArtnaeRuntime Catch2::Catch2WithMain)
target_compile_definitions(ArtnaeRuntimeTests PRIVATE
    "ARTNAE_DEMO_PROJECT_DIR=\"${CMAKE_SOURCE_DIR}/Games/OrbitDemo/Project\""
)
add_test(NAME ArtnaeRuntimeTests COMMAND ArtnaeRuntimeTests)
set_tests_properties(ArtnaeRuntimeTests PROPERTIES ENVIRONMENT "ALSOFT_DRIVERS=null")
