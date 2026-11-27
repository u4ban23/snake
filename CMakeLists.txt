cmake_minimum_required(VERSION 3.20)
project(snake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(snake main.cpp)

find_package(SDL3 REQUIRED CONFIG)
target_link_libraries(snake PRIVATE SDL3::SDL3)
