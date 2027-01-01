// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include <Simple1Lexer.h>
#include "checkLexemes.h"

using namespace NanoLexer;
using Lexer = Simple1Lexer<std::string>;

TEST(LexerTest1, TestHelloWorld) {
    std::string text = "Hello world";
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::id_, "Hello"}
                                                 , {Lexer::Lexeme::whitespace_, " "}
                                                 , {Lexer::Lexeme::id_, "world"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

// one unknown lexeme per failed attempt: consecutive unknown characters are not merged
TEST(LexerTest1, TestUnknown1) {
    std::string text = "Hello ***";
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::id_, "Hello"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::unknown_, "*"}
                                                        , {Lexer::Lexeme::unknown_, "*"}
                                                        , {Lexer::Lexeme::unknown_, "*"} };
    checkLexemes <Lexer, Lexer::Lexeme> (text, expectedLexemes);
}

TEST(LexerTest1, TestUnknown2) {
    std::string text = "Hello ***world";
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::id_, "Hello"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::unknown_, "*"}
                                                        , {Lexer::Lexeme::unknown_, "*"}
                                                        , {Lexer::Lexeme::unknown_, "*"}
                                                        , {Lexer::Lexeme::id_, "world" } };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

TEST(LexerTest1, TestKeyword) {
    std::string text = "class world";
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::class_, "class"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::id_, "world"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

// an unnamed expression made only of letters is named after itself; any other unnamed expression gets '_lexeme_N'
TEST(LexerTest1, UnnamedExpressionNames) {
    std::string text = "while if";
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::while_, "while"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::_lexeme_3_, "if"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
    Lexer lexer(text);
    ASSERT_STREQ("while", lexer.getLexemeName(Lexer::Lexeme::while_));
    ASSERT_STREQ("_lexeme_3", lexer.getLexemeName(Lexer::Lexeme::_lexeme_3_));
}
