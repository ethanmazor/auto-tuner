# Host tests and tools for components/tuner_core. Build and run:
#   cmake -B build && cmake --build build && ./build/tests
#   ./build/analyze data/E2_take1.txt
cmake_minimum_required(VERSION 3.16)
project(tuner_host_test C)

set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra -O2)

add_subdirectory(../components/tuner_core tuner_core)

add_executable(tests test_main.c recording.c)
target_link_libraries(tests PRIVATE tuner_core)
target_compile_definitions(tests PRIVATE DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

add_executable(analyze analyze.c recording.c)
target_link_libraries(analyze PRIVATE tuner_core)
