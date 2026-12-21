cmake_minimum_required(VERSION 3.22)
project(FPS LANGUAGES C CXX)

# This directory also builds independently against an Artnae checkout.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(ARTNAE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Artnae source checkout")
    add_subdirectory("${ARTNAE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/artnae" EXCLUDE_FROM_ALL)
endif()

add_executable(FPS main.cpp)
target_link_libraries(FPS PRIVATE ArtnaeRuntime)
target_compile_definitions(FPS PRIVATE "GAME_PROJECT_FILE=\"$<TARGET_FILE_DIR:FPS>/Project/FPS.art\"")
add_custom_command(TARGET FPS POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/Project" "$<TARGET_FILE_DIR:FPS>/Project" VERBATIM)
