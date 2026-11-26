cmake_minimum_required(VERSION 3.16)
project(msb_atm VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---- Core library: every class except the demo entry point ----
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(msb_atm_core STATIC ${CORE_SOURCES})
target_include_directories(msb_atm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(msb_atm_core PUBLIC /W4)
else()
    target_compile_options(msb_atm_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

# ---- Demo executable ----
add_executable(atm src/main.cpp)
target_link_libraries(atm PRIVATE msb_atm_core)

# ---- Unit tests ----
include(CTest)
if(BUILD_TESTING)
    file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
    add_executable(run_tests ${TEST_SOURCES})
    target_include_directories(run_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(run_tests PRIVATE msb_atm_core)
    add_test(NAME unit_tests COMMAND run_tests)
    add_test(NAME demo_smoke_test COMMAND atm)
endif()
