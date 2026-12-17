add_executable(ArtnaeTests
    AssetCatalogTests.cpp
    CoreTests.cpp
    ECSTests.cpp
    MathTests.cpp
    SceneTests.cpp
    SceneSerializationTests.cpp
    ReflectionTests.cpp
)

target_link_libraries(ArtnaeTests PRIVATE Artnae Catch2::Catch2WithMain)
target_include_directories(ArtnaeTests PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Artnae)
add_test(NAME ArtnaeTests COMMAND ArtnaeTests)

add_executable(ArtnaeGraphicsTests GraphicsTests.cpp)
target_link_libraries(ArtnaeGraphicsTests PRIVATE ArtnaeEditor Catch2::Catch2WithMain)
target_include_directories(ArtnaeGraphicsTests PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Artnae)
target_compile_definitions(ArtnaeGraphicsTests PRIVATE
    "ARTNAE_TEST_ASSET_DIR=\"${CMAKE_SOURCE_DIR}/Sandbox/assets\""
)

add_test(NAME ArtnaeGraphicsTests COMMAND ArtnaeGraphicsTests)
set_tests_properties(ArtnaeGraphicsTests PROPERTIES SKIP_RETURN_CODE 4)
