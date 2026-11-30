cmake_minimum_required(VERSION 3.15)

project(GENESIS VERSION 1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(GENESIS_BUILD_CLIENT "Build the raylib client" ON)
option(GENESIS_BUILD_TESTS "Build the sim tests" ON)

# data/cards.json is compiled into the sim as a generated header (embedded::CARDS_JSON), so no
# program reads it at runtime. Editing the JSON regenerates the header on the next build.
set(CARDS_JSON ${CMAKE_SOURCE_DIR}/data/cards.json)
set(GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
add_custom_command(
	OUTPUT ${GENERATED_DIR}/cards_json.hpp
	COMMAND ${CMAKE_COMMAND} -DINPUT=${CARDS_JSON} -DOUTPUT=${GENERATED_DIR}/cards_json.hpp -DNAME=CARDS_JSON
	        -P ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
	DEPENDS ${CARDS_JSON} ${CMAKE_SOURCE_DIR}/cmake/embed.cmake
	COMMENT "Embedding data/cards.json")

file(GLOB_RECURSE SIM_SOURCES CONFIGURE_DEPENDS src/sim/*.cpp)
add_library(genesis_sim ${SIM_SOURCES} ${GENERATED_DIR}/cards_json.hpp)
target_include_directories(genesis_sim PRIVATE ${GENERATED_DIR})

# POSIX TCP framing and sockets, no raylib: shared by the server and the client.
file(GLOB_RECURSE NET_SOURCES CONFIGURE_DEPENDS src/net/*.cpp)
add_library(genesis_net ${NET_SOURCES})

find_package(Threads REQUIRED)

add_executable(genesis_server src/server_main.cpp)
target_include_directories(genesis_server PRIVATE src)
target_link_libraries(genesis_server PRIVATE genesis_sim genesis_net Threads::Threads)

if(GENESIS_BUILD_CLIENT)
	find_package(raylib REQUIRED)

	file(GLOB_RECURSE PAGES_SOURCES CONFIGURE_DEPENDS src/pages/*.cpp)
	file(GLOB_RECURSE RENDER_SOURCES CONFIGURE_DEPENDS src/render/*.cpp)
	file(GLOB_RECURSE SESSION_SOURCES CONFIGURE_DEPENDS src/session/*.cpp)
	add_executable(genesis src/main.cpp src/flow.cpp src/server_process.cpp ${PAGES_SOURCES} ${RENDER_SOURCES} ${SESSION_SOURCES})
	target_link_libraries(genesis PRIVATE raylib genesis_sim genesis_net)
	# "Host Server" runs genesis_server from the client's directory, so always build it too.
	add_dependencies(genesis genesis_server)
endif()

if(GENESIS_BUILD_TESTS)
	find_package(Catch2 REQUIRED)

	file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
	add_executable(genesis_tests ${TEST_SOURCES})
	target_include_directories(genesis_tests PRIVATE src)
	target_compile_definitions(genesis_tests PRIVATE GENESIS_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
	target_link_libraries(genesis_tests PRIVATE genesis_sim genesis_net Catch2::Catch2WithMain)

	enable_testing()
	add_test(NAME genesis_tests COMMAND genesis_tests)
endif()
