cmake_minimum_required(VERSION 3.15)

project(GENESIS VERSION 1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GENESIS_BUILD_TESTS "Build the Catch2 test suite" ON)

find_package(raylib REQUIRED)

# Engine code with no raylib dependency: sim + networking. Shared by the game and the tests
# (and later a headless server).
file(GLOB_RECURSE GENESIS_CORE_SOURCES CONFIGURE_DEPENDS src/sim/*.cpp src/net/*.cpp)
add_library(genesis_core STATIC ${GENESIS_CORE_SOURCES})
target_include_directories(genesis_core PUBLIC src)

# The client app: everything else under src/ (main, flow, render, pages).
file(GLOB_RECURSE GENESIS_CLIENT_SOURCES CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM GENESIS_CLIENT_SOURCES ${GENESIS_CORE_SOURCES})
add_executable(genesis ${GENESIS_CLIENT_SOURCES})
target_link_libraries(genesis PRIVATE genesis_core raylib)

if(GENESIS_BUILD_TESTS)
	enable_testing()
	find_package(Catch2 3 REQUIRED)
	include(Catch)

	file(GLOB_RECURSE GENESIS_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
	add_executable(genesis_tests ${GENESIS_TEST_SOURCES})
	target_link_libraries(genesis_tests PRIVATE genesis_core Catch2::Catch2WithMain)

	catch_discover_tests(genesis_tests)
endif()
