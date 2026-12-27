# == GCESFA - CMake Build Configuration ==

cmake_minimum_required(VERSION 3.25)
project(gcesfa VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# == Options ==

option(BUILD_SHARED_LIBS      "Build GCESFA as a shared library" OFF)
option(GCESFA_BUILD_TESTS     "Build GCESFA tests"               ON)
option(GCESFA_ENABLE_THREADS  "Enable multithreaded processing"  ON)

if(GCESFA_ENABLE_THREADS)
    add_compile_definitions(GCESFA_ENABLE_THREADS=1)
endif()

if(BUILD_SHARED_LIBS)
    set(GCESFA_LIB_TYPE SHARED)
else()
    set(GCESFA_LIB_TYPE STATIC)
endif()

# == Dependencies ==

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/external/esfa)

# == Compiler Warnings ==

if(MSVC)
    set(GCESFA_WARNING_FLAGS
        /W4
        /permissive-
        /w14242
        /w14254
        /w14263
        /w14265
        /w14287
        /we4289
        /w14296
        /w14311
        /w14545
        /w14546
        /w14547
        /w14549
        /w14555
        /w14619
        /w14640
        /w14826
        /w14905
        /w14906
        /w14928
    )
else()
    set(GCESFA_WARNING_FLAGS
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wnon-virtual-dtor
        -Wold-style-cast
        -Wcast-align
        -Wunused
        -Wunused-macros
        -Wextra-semi
        -Woverloaded-virtual
        -Wconversion
        -Wsign-conversion
        -Wnull-dereference
        -Wdouble-promotion
        -Wformat=2
        -Wimplicit-fallthrough
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|AppleClang")
        list(APPEND GCESFA_WARNING_FLAGS
            -Wheader-hygiene
            -Wunreachable-code-aggressive
        )
    endif()
endif()

# == Includes / Building ==

set(GCESFA_PUBLIC_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(GCESFA_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")

set(GCESFA_SOURCES
    ${GCESFA_SRC}/gcesfa.cpp
    ${GCESFA_SRC}/search.cpp
    ${GCESFA_SRC}/logger.cpp
    ${GCESFA_SRC}/progress.cpp
    ${GCESFA_SRC}/worker.cpp
    ${GCESFA_SRC}/compression/yaz0.cpp
    ${GCESFA_SRC}/compression/gzip.cpp
    ${GCESFA_SRC}/compression/miniz.c
)

# gcesfa formats

file(GLOB_RECURSE GCESFA_FORMAT_SOURCES CONFIGURE_DEPENDS
    "${GCESFA_SRC}/formats/*.cpp"
)

add_library(gcesfa_formats OBJECT ${GCESFA_FORMAT_SOURCES})
target_include_directories(gcesfa_formats PRIVATE ${GCESFA_PUBLIC_INCLUDES})
target_link_libraries(gcesfa_formats PRIVATE esfa)
target_compile_options(gcesfa_formats PRIVATE ${GCESFA_WARNING_FLAGS})

set_target_properties(gcesfa_formats PROPERTIES
    POSITION_INDEPENDENT_CODE ON
)

# gcesfa lib

add_library(gcesfa ${GCESFA_LIB_TYPE}
    ${GCESFA_SOURCES}
    $<TARGET_OBJECTS:gcesfa_formats>
)
target_include_directories(gcesfa PUBLIC ${GCESFA_PUBLIC_INCLUDES})
target_link_libraries(gcesfa PUBLIC esfa)
target_compile_options(gcesfa PRIVATE ${GCESFA_WARNING_FLAGS})
set_target_properties(gcesfa PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)


# == Binary / Tests ==

if(GCESFA_BUILD_TESTS)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/test)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/test/roundtrip)
endif()
