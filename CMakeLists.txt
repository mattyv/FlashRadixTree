cmake_minimum_required(VERSION 3.10)

# Set the project name and version
project(MyProject VERSION 1.0)

# Specify the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Set the build type if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Add the executable without USE_SPLAY_TREE defined
add_executable(FlashRadixTree main.cpp)
# Add another executable with USE_SPLAY_TREE defined
add_executable(FlashRadixTreeWithSplay main.cpp) # Use the same main.cpp file
target_compile_definitions(FlashRadixTreeWithSplay PRIVATE USE_SPLAY_TREE=1)
# default sample data file for -t
target_compile_definitions(FlashRadixTree PRIVATE FRT_SAMPLE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt")
target_compile_definitions(FlashRadixTreeWithSplay PRIVATE FRT_SAMPLE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt")

# Set compiler flags for Release build (including -O3 optimization)
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O2")

# Include header files if needed
#include_directories(${PROJECT_SOURCE_DIR}/M1-Cycles)

# Link libraries if needed
# target_link_libraries(FlashRadixTree PRIVATE some_library)
# target_link_libraries(FlashRadixTreeWithSplay PRIVATE some_library)

# Linux benchmark harness (see bench/bench_linux.cpp)
add_executable(bench_linux bench/bench_linux.cpp)

# Failure injection into every heap allocation (replaces global operator new, so it is separate from the main tests)
add_executable(alloc_fail_test alloc_fail_test.cpp)
add_executable(alloc_fail_test_splay alloc_fail_test.cpp)
target_compile_definitions(alloc_fail_test_splay PRIVATE USE_SPLAY_TREE=1)

# Tests: "ctest" runs the unit tests of both trees (on the sample data file, which main needs) and the failure injection
enable_testing()
add_test(NAME FlashRadixTree COMMAND FlashRadixTree -f ${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt)
add_test(NAME FlashRadixTreeWithSplay COMMAND FlashRadixTreeWithSplay -f ${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt)
add_test(NAME alloc_fail_test COMMAND alloc_fail_test)
add_test(NAME alloc_fail_test_splay COMMAND alloc_fail_test_splay)
