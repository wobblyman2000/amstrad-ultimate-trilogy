cmake_minimum_required(VERSION 3.16)
project(SorceryUltra VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

add_executable(SorceryUltra src/main.cpp)
target_include_directories(SorceryUltra PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${SDL2_INCLUDE_DIRS})
target_link_libraries(SorceryUltra PRIVATE ${SDL2_LIBRARIES} pthread m)
target_compile_options(SorceryUltra PRIVATE -O2 -Wall -Wextra -Wno-unused-parameter)
