add_executable(ArtnaeTests
    CoreTests.cpp
    ECSTests.cpp
    MathTests.cpp
)

target_link_libraries(ArtnaeTests PRIVATE Artnae Catch2::Catch2WithMain)
target_include_directories(ArtnaeTests PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Artnae)

add_test(NAME ArtnaeTests COMMAND ArtnaeTests)
