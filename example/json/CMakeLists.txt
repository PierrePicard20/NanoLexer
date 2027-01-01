# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: MIT-0

add_executable(json main.cpp)
target_compile_features(json PRIVATE cxx_std_20)
add_nanolex_lexer(json Json)
