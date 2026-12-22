cmake_minimum_required(VERSION 3.28)
project(GDBot VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

include(FetchContent)
FetchContent_Declare(slc
    GIT_REPOSITORY https://github.com/silicate-bot/slc.git
    GIT_TAG 56ca7e8e088ce3617ddab2fc606ee954bafc9d45)
FetchContent_GetProperties(slc)
if(NOT slc_POPULATED)
    FetchContent_Populate(slc)
endif()
# Upstream includes <print> even when its inspection-only printing is disabled.
# Keep serialization intact, and guard that include for GCC 13 portability.
file(READ "${slc_SOURCE_DIR}/include/slc/formats/v3/section.hpp" SLC_SECTION)
string(REPLACE "#include <print>" "#ifdef SLC_INSPECT\n#include <print>\n#endif" SLC_SECTION "${SLC_SECTION}")
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/slc-portable/slc/formats/v3")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/slc-portable/slc/formats/v3/section.hpp" "${SLC_SECTION}")
add_library(gdbot_core INTERFACE)
target_include_directories(gdbot_core INTERFACE src)
target_include_directories(gdbot_core SYSTEM INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}/slc-portable ${slc_SOURCE_DIR}/include)

option(GDBOT_TESTS_ONLY "Build portable search and SLC interoperability tests" OFF)
if(GDBOT_TESTS_ONLY)
    enable_testing()
    add_executable(gdbot_tests tests/core.cpp)
    target_link_libraries(gdbot_tests PRIVATE gdbot_core)
    add_test(NAME core COMMAND gdbot_tests)
    return()
endif()

if(NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Define GEODE_SDK with the path to Geode SDK 6.1.0")
endif()
add_library(${PROJECT_NAME} SHARED src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE gdbot_core)
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
setup_geode_mod(${PROJECT_NAME})
