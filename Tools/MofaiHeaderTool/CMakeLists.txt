add_executable(MofaiHeaderTool main.cpp)

target_compile_features(MofaiHeaderTool PRIVATE cxx_std_20)

set_property(TARGET MofaiHeaderTool PROPERTY RUNTIME_OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)

if(MOFAI_INSTALL_SDK)
    include(GNUInstallDirs)
    install(TARGETS MofaiHeaderTool
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()

find_program(MF_CLANG_EXECUTABLE NAMES clang++ clang++-21 clang++-20 clang++-19 clang++-18)

function(mofai_generate_reflection target)
    if(NOT MF_CLANG_EXECUTABLE)
        message(STATUS "MofaiHeaderTool: clang++ not found; skipping build-time reflection codegen for ${target}")
        return()
    endif()

    cmake_parse_arguments(ARG "" "OUTPUT_DIR" "HEADERS;INCLUDE_DIRS" ${ARGN})
    if(NOT ARG_OUTPUT_DIR)
        set(ARG_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/GeneratedReflection/${target}")
    endif()

    set(_include_args "-I${CMAKE_SOURCE_DIR}/Engine/Mofai")
    foreach(_dir IN LISTS ARG_INCLUDE_DIRS)
        list(APPEND _include_args "-I${_dir}")
    endforeach()

    foreach(_header IN LISTS ARG_HEADERS)
        get_filename_component(_abs_header "${_header}" ABSOLUTE)
        get_filename_component(_stem "${_abs_header}" NAME_WE)
        set(_generated_cpp "${ARG_OUTPUT_DIR}/${_stem}.generated.cpp")

        add_custom_command(
            OUTPUT "${_generated_cpp}"
            COMMAND $<TARGET_FILE:MofaiHeaderTool>
                "${_abs_header}"
                "${ARG_OUTPUT_DIR}"
                --output "${_generated_cpp}"
                --include "${_abs_header}"
                --clang "${MF_CLANG_EXECUTABLE}"
                ${_include_args}
            DEPENDS MofaiHeaderTool "${_abs_header}"
            COMMENT "MofaiHeaderTool: generating reflection for ${_abs_header}"
            VERBATIM
        )

        target_sources(${target} PRIVATE "${_generated_cpp}")
    endforeach()
endfunction()
