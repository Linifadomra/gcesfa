enable_testing()

set(ESFA_TEST_DIR ${CMAKE_SOURCE_DIR})

add_executable(test_bti test_bti.cpp)
target_link_libraries(test_bti PRIVATE gcesfa esfa)
add_test(
    NAME    test_bti
    COMMAND test_bti
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_msm test_msm.cpp)
target_link_libraries(test_msm PRIVATE gcesfa esfa)
add_test(
    NAME    test_msm
    COMMAND test_msm
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_pdt test_pdt.cpp)
target_link_libraries(test_pdt PRIVATE gcesfa esfa)
add_test(
    NAME    test_pdt
    COMMAND test_pdt
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bun test_bun.cpp)
target_link_libraries(test_bun PRIVATE gcesfa esfa)
add_test(
    NAME    test_bun
    COMMAND test_bun
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_rarc test_rarc.cpp)
target_link_libraries(test_rarc PRIVATE gcesfa esfa)
add_test(
    NAME    test_rarc
    COMMAND test_rarc
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_blo test_blo.cpp)
target_link_libraries(test_blo PRIVATE gcesfa esfa)
add_test(
    NAME    test_blo
    COMMAND test_blo
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bmg test_bmg.cpp)
target_link_libraries(test_bmg PRIVATE gcesfa esfa)
add_test(
    NAME    test_bmg
    COMMAND test_bmg
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_dzs test_dzs.cpp)
target_link_libraries(test_dzs PRIVATE gcesfa esfa)
add_test(
    NAME    test_dzs
    COMMAND test_dzs
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_dzb test_dzb.cpp)
target_link_libraries(test_dzb PRIVATE gcesfa esfa)
add_test(
    NAME    test_dzb
    COMMAND test_dzb
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_kcl test_kcl.cpp)
target_link_libraries(test_kcl PRIVATE gcesfa esfa)
add_test(
    NAME    test_kcl
    COMMAND test_kcl
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bmd test_bmd.cpp)
target_link_libraries(test_bmd PRIVATE gcesfa esfa)
add_test(
    NAME    test_bmd
    COMMAND test_bmd
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bck test_bck.cpp)
target_link_libraries(test_bck PRIVATE gcesfa esfa)
add_test(
    NAME    test_bck
    COMMAND test_bck
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_btk test_btk.cpp)
target_link_libraries(test_btk PRIVATE gcesfa esfa)
add_test(
    NAME    test_btk
    COMMAND test_btk
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_btp test_btp.cpp)
target_link_libraries(test_btp PRIVATE gcesfa esfa)
add_test(
    NAME    test_btp
    COMMAND test_btp
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_brk test_brk.cpp)
target_link_libraries(test_brk PRIVATE gcesfa esfa)
add_test(
    NAME    test_brk
    COMMAND test_brk
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bpk test_bpk.cpp)
target_link_libraries(test_bpk PRIVATE gcesfa esfa)
add_test(
    NAME    test_bpk
    COMMAND test_bpk
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_blk test_blk.cpp)
target_link_libraries(test_blk PRIVATE gcesfa esfa)
add_test(
    NAME    test_blk
    COMMAND test_blk
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bca test_bca.cpp)
target_link_libraries(test_bca PRIVATE gcesfa esfa)
add_test(
    NAME    test_bca
    COMMAND test_bca
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bva test_bva.cpp)
target_link_libraries(test_bva PRIVATE gcesfa esfa)
add_test(
    NAME    test_bva
    COMMAND test_bva
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bls test_bls.cpp)
target_link_libraries(test_bls PRIVATE gcesfa esfa)
add_test(
    NAME    test_bls
    COMMAND test_bls
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_jpc test_jpc.cpp)
target_link_libraries(test_jpc PRIVATE gcesfa esfa)
add_test(
    NAME    test_jpc
    COMMAND test_jpc
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)

add_executable(test_bfn test_bfn.cpp)
target_link_libraries(test_bfn PRIVATE gcesfa esfa)
add_test(
    NAME    test_bfn
    COMMAND test_bfn
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
