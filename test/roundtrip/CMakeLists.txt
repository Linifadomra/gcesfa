add_executable(roundtrip_test main.cpp)

target_link_libraries(roundtrip_test
    PRIVATE
        gcesfa
)

target_include_directories(roundtrip_test
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../external/esfa/include
)

# Set output directory
set_target_properties(roundtrip_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
