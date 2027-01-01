# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required (VERSION 3.8)

project(testgen)

include_directories(${CMAKE_CURRENT_BINARY_DIR})

set(SRCS
	testgen.cpp
	arithmeticLexer.cpp
	cMultilineCommentLexer.cpp
	cppLexer.cpp
	simpleLexer1.cpp
	stateLexers.cpp
	unicodeLexer.cpp
	keywordLexers.cpp
	verbatimLexer.cpp
	)
	
set(HEADERS
	lexgen.h
	keywordLexerDefinitions.h
    )

add_executable(testgen ${SRCS} ${HEADERS})

set(EXECUTABLE_OUTPUT_PATH bin/${CMAKE_BUILD_TYPE})

target_link_libraries(testgen NanoLexer)
target_compile_features(testgen PRIVATE cxx_std_20)

add_custom_command(TARGET testgen POST_BUILD
                   COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/lexer_sk $<TARGET_FILE_DIR:testgen>/lexer_sk)
# testgen itself is run by tests/CMakeLists.txt to generate the lexers used by the tests
