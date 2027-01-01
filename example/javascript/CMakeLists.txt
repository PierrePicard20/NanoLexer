# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: MIT-0

add_executable(javascript main.cpp)
target_compile_features(javascript PRIVATE cxx_std_20)
add_nanolex_lexer(javascript JavaScript)
