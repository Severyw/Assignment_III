cmake_minimum_required(VERSION 3.16)
project(print_queue LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Core logic shared by the app and the tests
add_library(print_queue_core STATIC
    job.cpp
    planner.cpp
    report.cpp
    diagnostics.cpp
)
target_include_directories(print_queue_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(print_queue_core PUBLIC -Wall -Wextra -pedantic)

# Main program: ./print_queue [demo|busy|bulk] [--info|--debug]
add_executable(print_queue main.cpp)
target_link_libraries(print_queue PRIVATE print_queue_core)

# Tests: ./tests
add_executable(tests tests.cpp)
target_link_libraries(tests PRIVATE print_queue_core)

enable_testing()
add_test(NAME tests COMMAND tests)

# UBSan build of the program: ./print_queue_ubsan bulk
# (Apple Clang ships the UBSan runtime, so this works on macOS)
add_executable(print_queue_ubsan EXCLUDE_FROM_ALL
    main.cpp job.cpp planner.cpp report.cpp diagnostics.cpp)
target_include_directories(print_queue_ubsan PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(print_queue_ubsan PRIVATE
    -Wall -Wextra -pedantic -O1 -g
    -fsanitize=undefined -fno-sanitize-recover=undefined)
target_link_options(print_queue_ubsan PRIVATE
    -fsanitize=undefined -fno-sanitize-recover=undefined)
