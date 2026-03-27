cmake_minimum_required(VERSION 3.20)
project(my_allocator)

set(CMAKE_CXX_STANDARD 17)

# Two build targets:
# 1. `allocator`      — release build for benchmarking (fast)
# 2. `allocator_asan` — debug build with AddressSanitizer (correctness)

add_executable(allocator
    src/allocator.cpp
    tests/main.cpp
)
target_compile_options(allocator PRIVATE -O2)
target_link_libraries(allocator PRIVATE pthread)

add_executable(allocator_asan
    src/allocator.cpp
    tests/main.cpp
)
target_compile_options(allocator_asan PRIVATE -O1 -fsanitize=address -g)
target_link_options(allocator_asan PRIVATE -fsanitize=address)
target_link_libraries(allocator_asan PRIVATE pthread)