# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: MIT-0

# The generator: a program using the NanoLexer library. Only this program is linked with the library.
add_executable(generate_arithmetic generator.cpp)
target_link_libraries(generate_arithmetic PRIVATE NanoLexer::NanoLexer)
target_compile_features(generate_arithmetic PRIVATE cxx_std_20)

# generateFiles() looks for the skeleton directory lexer_sk next to the running executable.
add_custom_command(TARGET generate_arithmetic POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${NanoLexer_LEXER_SK_DIR}"
        "$<TARGET_FILE_DIR:generate_arithmetic>/lexer_sk"
    COMMENT "Copying the NanoLexer skeleton files"
)

# Runs the generator when it changes.
set(output_dir ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
    OUTPUT ${output_dir}/ArithmeticLexer.h
    COMMAND generate_arithmetic ${output_dir}
    DEPENDS generate_arithmetic
    COMMENT "Generating ArithmeticLexer.h"
    VERBATIM
)

# The calculator: uses the generated lexer, not the library.
add_executable(arithmetic main.cpp ${output_dir}/ArithmeticLexer.h)
target_include_directories(arithmetic PRIVATE ${output_dir})
target_compile_features(arithmetic PRIVATE cxx_std_20)
