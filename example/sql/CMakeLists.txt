# SPDX-FileCopyrightText: 2021-2027 Pierre Picard
# SPDX-License-Identifier: MIT-0

add_executable(sql main.cpp)
target_compile_features(sql PRIVATE cxx_std_20)
add_nanolex_lexer(sql Sql)
