cmake_minimum_required(VERSION 3.14)

# Set the project name and version
project(MyProject VERSION 1.0)

# Specify the C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Set the build type if not specified
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Release flags: -O3 (set before any target or fetched dependency is added; this used to end up as "-O3 -DNDEBUG -O2")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Add the executable without USE_SPLAY_TREE defined
add_executable(FlashRadixTree main.cpp)
# Add another executable with USE_SPLAY_TREE defined
add_executable(FlashRadixTreeWithSplay main.cpp) # Use the same main.cpp file
target_compile_definitions(FlashRadixTreeWithSplay PRIVATE USE_SPLAY_TREE=1)
# default sample data file for -t
target_compile_definitions(FlashRadixTree PRIVATE FRT_SAMPLE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt")
target_compile_definitions(FlashRadixTreeWithSplay PRIVATE FRT_SAMPLE_DATA="${CMAKE_CURRENT_SOURCE_DIR}/sample_data.txt")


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

# Google Benchmark suite (opt-in, so the normal build and CI download nothing): cmake -DFRT_BENCHMARKS=ON
# Uses an installed Google Benchmark if found, otherwise fetches a pinned release.
option(FRT_BENCHMARKS "Build the Google Benchmark suite (bench/gbench.cpp)" OFF)
if(FRT_BENCHMARKS)
  find_package(benchmark 1.8 QUIET)
  if(NOT benchmark_FOUND)
    include(FetchContent)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_DOWNLOAD_DEPENDENCIES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(benchmark
      GIT_REPOSITORY https://github.com/google/benchmark.git
      GIT_TAG v1.9.5)
    FetchContent_MakeAvailable(benchmark)
  endif()
  add_executable(frt_gbench bench/gbench.cpp)
  target_link_libraries(frt_gbench PRIVATE benchmark::benchmark)
  # USE_SPLAY_TREE changes the tree's types, so the splay variant is a separate program
  add_executable(frt_gbench_splay bench/gbench.cpp)
  target_compile_definitions(frt_gbench_splay PRIVATE USE_SPLAY_TREE=1)
  target_link_libraries(frt_gbench_splay PRIVATE benchmark::benchmark)
endif()
