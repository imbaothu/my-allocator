cmake_minimum_required(VERSION 3.20)
project(my_allocator)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address")

add_executable(allocator src/allocator.cpp tests/main.cpp)