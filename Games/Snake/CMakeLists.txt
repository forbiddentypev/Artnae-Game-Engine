cmake_minimum_required(VERSION 3.22)
project(Snake LANGUAGES C CXX)

# This directory also builds independently against an Artnae checkout.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(ARTNAE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Artnae source checkout")
    add_subdirectory("${ARTNAE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/artnae" EXCLUDE_FROM_ALL)
endif()

add_executable(Snake main.cpp)
target_link_libraries(Snake PRIVATE ArtnaeRuntime)
target_compile_definitions(Snake PRIVATE "GAME_PROJECT_FILE=\"$<TARGET_FILE_DIR:Snake>/Project/Snake.art\"")
add_custom_command(TARGET Snake POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/Project" "$<TARGET_FILE_DIR:Snake>/Project" VERBATIM)
