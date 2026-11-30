cmake_minimum_required(VERSION 3.15)

project(GENESIS VERSION 1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GENESIS_BUILD_CLIENT "Build the raylib client" ON)
option(GENESIS_BUILD_TESTS "Build the sim tests" ON)

file(GLOB_RECURSE SIM_SOURCES CONFIGURE_DEPENDS src/sim/*.cpp)
add_library(genesis_sim ${SIM_SOURCES})

add_executable(genesis_server src/server_main.cpp)
target_link_libraries(genesis_server PRIVATE genesis_sim)

if(GENESIS_BUILD_CLIENT)
	find_package(raylib REQUIRED)

	file(GLOB_RECURSE PAGES_SOURCES CONFIGURE_DEPENDS src/pages/*.cpp)
	file(GLOB_RECURSE RENDER_SOURCES CONFIGURE_DEPENDS src/render/*.cpp)
	add_executable(genesis src/main.cpp src/flow.cpp ${PAGES_SOURCES} ${RENDER_SOURCES})
	target_link_libraries(genesis PRIVATE raylib genesis_sim)
endif()

if(GENESIS_BUILD_TESTS)
	find_package(Catch2 REQUIRED)

	file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
	add_executable(genesis_tests ${TEST_SOURCES})
	target_include_directories(genesis_tests PRIVATE src)
	target_compile_definitions(genesis_tests PRIVATE GENESIS_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
	target_link_libraries(genesis_tests PRIVATE genesis_sim Catch2::Catch2WithMain)

	enable_testing()
	add_test(NAME genesis_tests COMMAND genesis_tests)
endif()
