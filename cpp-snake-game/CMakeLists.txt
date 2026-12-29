cmake_minimum_required(VERSION 3.16)
project(cpp-snake-game LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(snake src/main.cpp)
target_include_directories(snake PRIVATE include)

if(MSVC)
  target_compile_options(snake PRIVATE /W4)
else()
  target_compile_options(snake PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_test(NAME snake-self-test COMMAND snake --self-test)
