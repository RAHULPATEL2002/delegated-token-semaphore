cmake_minimum_required(VERSION 3.16)
project(DTS_Benchmark)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
    add_compile_options(/O2 /EHsc)
else()
    add_compile_options(-O2)
endif()

find_package(Threads REQUIRED)

add_executable(dts_benchmark
    src/main.cpp
    src/benchmark.cpp
)

target_link_libraries(dts_benchmark PRIVATE Threads::Threads)
set_target_properties(dts_benchmark PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

