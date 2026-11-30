# Turns a file into a C++ header holding its bytes, so the program doesn't read it at runtime.
#   cmake -DINPUT=<file> -DOUTPUT=<header> -DNAME=<identifier> -P embed.cmake
# The header defines embedded::<NAME>, a std::string_view over the file's contents.
file(READ "${INPUT}" hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "'\\\\x\\1'," bytes "${hex}")
# 16 bytes per line keeps the header readable in a diff or an editor.
string(REGEX REPLACE "(('\\\\x[0-9a-f][0-9a-f]',){16})" "\\1\n\t\t" bytes "${bytes}")
cmake_path(GET INPUT FILENAME input_name)
file(WRITE "${OUTPUT}"
"// Generated from ${input_name} by cmake/embed.cmake at build time. Do not edit.
#pragma once
#include <string_view>

namespace embedded
{
	inline constexpr char ${NAME}_BYTES[] = {
		${bytes}'\\0'};
	inline constexpr std::string_view ${NAME}(${NAME}_BYTES, sizeof(${NAME}_BYTES) - 1);
}
")
