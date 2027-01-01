// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>

template <typename Lexeme>
struct Token
{
    Lexeme lex;
    std::string str;
};

template <typename Lexer, typename Lexeme>
void checkLexemes(const std::string& str, const std::vector<Token<Lexeme>>& lexemes)
{
    std::string text(str);
    Lexer lexer(text);

    int count = 0;
    Lexeme  lex;
    while ((lex = lexer.lex()) != Lexeme::eof_)
    {
        ASSERT_FALSE(lexemes.size() <= count);  // Found more lexemes than expected
        ASSERT_EQ(lexemes[count].lex, lex);
        ASSERT_EQ(lexemes[count].str, lexer.getMatchString());
        count++;
    }
    ASSERT_FALSE(lexemes.size() > count);     // Found less lexemes than expected
}
