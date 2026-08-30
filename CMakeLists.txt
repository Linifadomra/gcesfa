# == GCESFA - CMake Build Configuration ==

cmake_minimum_required(VERSION 3.25)
project(gcesfa VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# == Options ==

option(BUILD_SHARED_LIBS  "Build GCESFA as a shared library" OFF)
option(GCESFA_BUILD_TESTS "Build GCESFA tests"               OFF)

if(BUILD_SHARED_LIBS)
    set(GCESFA_LIB_TYPE SHARED)
else()
    set(GCESFA_LIB_TYPE STATIC)
endif()

# == Dependencies ==

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/external/esfa)

# == Includes / Building ==

set(GCESFA_PUBLIC_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(GCESFA_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")

set(GCESFA_SOURCES
    ${GCESFA_SRC}/gcesfa.cpp
    ${GCESFA_SRC}/search.cpp
    ${GCESFA_SRC}/logger.cpp
    ${GCESFA_SRC}/progress.cpp
)

# gcesfa formats

file(GLOB GCESFA_FORMAT_SOURCES CONFIGURE_DEPENDS
    "${GCESFA_SRC}/formats/*.cpp"
)

add_library(gcesfa_formats OBJECT ${GCESFA_FORMAT_SOURCES})
target_include_directories(gcesfa_formats PRIVATE ${GCESFA_PUBLIC_INCLUDES})
target_link_libraries(gcesfa_formats PRIVATE esfa)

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
set_target_properties(gcesfa PROPERTIES
    VERSION   ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)

# == Binary / Tests ==

if(GCESFA_BUILD_TESTS)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/test)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/test/roundtrip)
endif()
