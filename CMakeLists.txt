
cmake_minimum_required(VERSION 3.16)

project(Arenix LANGUAGES C CXX)

if(NOT DEFINED RA_INCLUDE_DIR)
    set(RA_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
endif()

add_library(region_alloc STATIC
    src/region_alloc.cpp
)

target_include_directories(region_alloc
    PUBLIC
        "${RA_INCLUDE_DIR}"
)

target_compile_features(region_alloc PUBLIC cxx_std_17)
