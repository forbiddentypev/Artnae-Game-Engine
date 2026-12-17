cmake_minimum_required(VERSION 3.20)

project(ArtnaeWorkspace)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Output directories (like Premake)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/${CMAKE_BUILD_TYPE})

# Add subdirectories
add_subdirectory(Engine)
add_subdirectory(Tools/ArtnaeHeaderTool)
add_subdirectory(Sandbox)

if(BUILD_TESTING)
    add_subdirectory(Engine/External/Catch2)
    add_subdirectory(Tests)
endif()
