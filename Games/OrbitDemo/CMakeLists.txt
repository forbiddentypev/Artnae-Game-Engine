cmake_minimum_required(VERSION 3.22)
project(OrbitDemo LANGUAGES C CXX)

# This directory also builds independently against an Artnae checkout.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(ARTNAE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Artnae source checkout")
    add_subdirectory("${ARTNAE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/artnae" EXCLUDE_FROM_ALL)
endif()

add_executable(OrbitDemo main.cpp)
target_link_libraries(OrbitDemo PRIVATE ArtnaeRuntime)
target_compile_definitions(OrbitDemo PRIVATE
    "ORBIT_PROJECT_FILE=\"$<TARGET_FILE_DIR:OrbitDemo>/Project/Orbit.art\"")
add_custom_command(TARGET OrbitDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/Project" "$<TARGET_FILE_DIR:OrbitDemo>/Project"
    VERBATIM)
