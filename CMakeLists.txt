cmake_minimum_required(VERSION 3.15)

project(GENESIS VERSION 1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(raylib REQUIRED)

file(GLOB_RECURSE GENESIS_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_executable(genesis ${GENESIS_SOURCES})
target_link_libraries(genesis PRIVATE raylib)
