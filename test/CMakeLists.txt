enable_testing()

set(ESFA_TEST_DIR ${CMAKE_SOURCE_DIR})

add_executable(test_bti test_bti.cpp)
target_link_libraries(test_bti PRIVATE gcesfa esfa)
add_test(
    NAME    test_bti
    COMMAND test_bti
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
