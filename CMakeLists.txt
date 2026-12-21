cmake_minimum_required(VERSION 3.22)

project(ArtnaeWorkspace)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(CTest)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories (like Premake)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})

# Add subdirectories
add_subdirectory(Engine)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_subdirectory(Tools/ArtnaeHeaderTool)
    add_subdirectory(Sandbox)
    
# Demo Games
    add_subdirectory(Games/OrbitDemo)
    add_subdirectory(Games/Snake)
    add_subdirectory(Games/EndlessRunner)
    add_subdirectory(Games/FPS)

    if(BUILD_TESTING)
        add_subdirectory(Engine/External/Catch2)
        add_subdirectory(Tests)
    endif()
endif()
