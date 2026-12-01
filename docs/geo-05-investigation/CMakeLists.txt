cmake_minimum_required(VERSION 3.20)
project(smd_geo05_investigation LANGUAGES CXX)

# Configure this directory independently from the production build.
set(BUILD_TESTING OFF)
set(SMD_BUILD_GEOMETRY ON)
set(SMD_BUILD_PARAMETRIC ON)
set(SMD_BUILD_GEO_VISUALISER OFF)
add_subdirectory(../.. smdviewer EXCLUDE_FROM_ALL)

add_executable(geo05-inventory inventory.cpp)
target_link_libraries(geo05-inventory PRIVATE smd-parametric-occt)
set_target_properties(geo05-inventory PROPERTIES CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(geo05-inventory PRIVATE /W4 /permissive- /utf-8 /fp:strict)
else()
    target_compile_options(geo05-inventory PRIVATE -Wall -Wextra -Wpedantic -ffp-contract=off)
endif()
