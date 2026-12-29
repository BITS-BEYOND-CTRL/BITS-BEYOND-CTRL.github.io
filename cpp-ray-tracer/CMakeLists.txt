cmake_minimum_required(VERSION 3.16)
project(cpp_ray_tracer CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(raytracer src/main.cpp)
target_include_directories(raytracer PRIVATE include)
find_package(Threads REQUIRED)
target_link_libraries(raytracer PRIVATE Threads::Threads)

if(MSVC)
  target_compile_options(raytracer PRIVATE /W4)
else()
  target_compile_options(raytracer PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME self_test COMMAND raytracer --self-test)
