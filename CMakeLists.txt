cmake_minimum_required(VERSION 3.16)
project(cpp17_simhash_ringbuf VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(simhash_ringbuf STATIC src/simhash64.cpp)
target_include_directories(simhash_ringbuf PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(MSVC)
    target_compile_options(simhash_ringbuf PRIVATE /W4 /WX)
else()
    target_compile_options(simhash_ringbuf PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(test_simhash_ringbuf tests/test_simhash_ringbuf.cpp)
target_link_libraries(test_simhash_ringbuf PRIVATE simhash_ringbuf Threads::Threads)
if(MSVC)
    target_compile_options(test_simhash_ringbuf PRIVATE /W4 /WX)
else()
    target_compile_options(test_simhash_ringbuf PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

add_executable(benchmark_simhash_ringbuf examples/benchmark.cpp)
target_link_libraries(benchmark_simhash_ringbuf PRIVATE simhash_ringbuf)
if(MSVC)
    target_compile_options(benchmark_simhash_ringbuf PRIVATE /O2 /W4 /WX)
else()
    target_compile_options(benchmark_simhash_ringbuf PRIVATE -O3 -Wall -Wextra -Wpedantic -Werror)
endif()

enable_testing()
add_test(NAME simhash_ringbuf_unit_tests COMMAND test_simhash_ringbuf)
