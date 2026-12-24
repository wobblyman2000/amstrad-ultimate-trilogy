cmake_minimum_required(VERSION 3.16)
project(FrankNSteinUltimate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)

add_executable(FrankNSteinUltimate
    src/main.cpp
)

target_include_directories(FrankNSteinUltimate PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(FrankNSteinUltimate PRIVATE
    ${SDL2_LIBRARIES}
    pthread
)
