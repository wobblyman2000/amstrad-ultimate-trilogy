cmake_minimum_required(VERSION 3.16)
project(QuackAJackUltimate VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

add_executable(QuackAJackUltimate src/main.cpp)
target_include_directories(QuackAJackUltimate PRIVATE ${SDL2_INCLUDE_DIRS} src)
target_link_libraries(QuackAJackUltimate PRIVATE ${SDL2_LIBRARIES} m)
target_compile_options(QuackAJackUltimate PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter)
