# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: MIT-0

cmake_minimum_required(VERSION 3.20)
project(NanoLexerExamples VERSION 2.0.0 LANGUAGES CXX)

find_package(NanoLexer REQUIRED)

# Each example is a program <target>, built with the lexer generated for it in <build>/<target>/generated/.

# Generates <name>Lexer.h from the description file <name>.nl of the current directory, each time the file changes, and
# makes it available to 'target'.
function(add_nanolex_lexer target name)
    set(output_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
    add_custom_command(
        OUTPUT ${output_dir}/${name}Lexer.h
        COMMAND NanoLexer::nanolex ${CMAKE_CURRENT_SOURCE_DIR}/${name}.nl -o ${output_dir} -Werror
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${name}.nl
        COMMENT "Generating ${name}Lexer.h"
        VERBATIM
    )
    target_sources(${target} PRIVATE ${output_dir}/${name}Lexer.h ${name}.nl)
    target_include_directories(${target} PRIVATE ${output_dir})
endfunction()

add_subdirectory(arithmetic)    # generator program using the C++ API
add_subdirectory(json)          # the others use description files and nanolex
add_subdirectory(sql)
add_subdirectory(javascript)
