enable_testing()

set(ESFA_TEST_DIR ${CMAKE_SOURCE_DIR})

function(add_gcesfa_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE gcesfa esfa)
    target_compile_options(${name} PRIVATE ${GCESFA_WARNING_FLAGS})
    add_test(
        NAME    ${name}
        COMMAND ${name}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    )
endfunction()

add_gcesfa_test(test_bti test_bti.cpp)
add_gcesfa_test(test_yaz0 test_yaz0.cpp)
add_gcesfa_test(test_msm test_msm.cpp)
add_gcesfa_test(test_pdt test_pdt.cpp)
add_gcesfa_test(test_bun test_bun.cpp)
add_gcesfa_test(test_rarc test_rarc.cpp)
add_gcesfa_test(test_blo test_blo.cpp)
add_gcesfa_test(test_bmg test_bmg.cpp)
add_gcesfa_test(test_dzs test_dzs.cpp)
add_gcesfa_test(test_dzb test_dzb.cpp)
add_gcesfa_test(test_kcl test_kcl.cpp)
add_gcesfa_test(test_bmd test_bmd.cpp)
add_gcesfa_test(test_bck test_bck.cpp)
add_gcesfa_test(test_btk test_btk.cpp)
add_gcesfa_test(test_btp test_btp.cpp)
add_gcesfa_test(test_brk test_brk.cpp)
add_gcesfa_test(test_bpk test_bpk.cpp)
add_gcesfa_test(test_blk test_blk.cpp)
add_gcesfa_test(test_bca test_bca.cpp)
add_gcesfa_test(test_bva test_bva.cpp)
add_gcesfa_test(test_bls test_bls.cpp)
add_gcesfa_test(test_jpc test_jpc.cpp)
add_gcesfa_test(test_bfn test_bfn.cpp)
