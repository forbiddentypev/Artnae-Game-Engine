add_executable(ArtnaeHeaderTool main.cpp)

target_compile_features(ArtnaeHeaderTool PRIVATE cxx_std_20)

set_property(TARGET ArtnaeHeaderTool PROPERTY RUNTIME_OUTPUT_DIRECTORY
    ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)
