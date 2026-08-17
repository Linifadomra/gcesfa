add_executable(test_bti test_bti.cpp)
target_link_libraries(test_bti PRIVATE gcesfa esfa)
add_test(
    NAME    test_bti
    COMMAND test_bti
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

add_executable(test_msm test_msm.cpp)
target_link_libraries(test_msm PRIVATE gcesfa esfa)
add_test(
    NAME    test_msm
    COMMAND test_msm
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

add_executable(test_pdt test_pdt.cpp)
target_link_libraries(test_pdt PRIVATE gcesfa esfa)
add_test(
    NAME    test_pdt
    COMMAND test_pdt
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

add_executable(test_bun test_bun.cpp)
target_link_libraries(test_bun PRIVATE gcesfa esfa)
add_test(
    NAME    test_bun
    COMMAND test_bun
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
)

foreach(test_target test_bti test_msm test_pdt test_bun)
    if(MSVC)
        target_compile_options(${test_target} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_target} PRIVATE -UNDEBUG)
    endif()
endforeach()
