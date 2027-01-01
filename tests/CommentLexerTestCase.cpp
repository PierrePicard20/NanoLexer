// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include <CommentsLexer.h>
#include "checkLexemes.h"

using namespace NanoLexer;
using Lexer = CommentsLexer<std::string>;


TEST(CommentsLexerTest, TestFail) {
    std::string text = "/*test";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::unknown_, "/*test"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

TEST(CommentsLexerTest, TestSimpleOk) {
    std::string text = "/*test*/";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::multilineComment_, "/*test*/"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

// The action of the new line rule of context Comment counts the lines inside a multiline comment.
TEST(CommentsLexerTest, LineAndRowAreTrackedThroughMultilineComment) {
    std::string text("/* x\r\n y\n z */\n/**/");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::multilineComment_, lexer.lex());
    ASSERT_EQ(3, lexer.getCurrentLine());
    ASSERT_EQ(6, lexer.getCurrentRow());     // after " z */"
    ASSERT_EQ(Lexer::Lexeme::new_line_, lexer.lex());
    ASSERT_EQ(Lexer::Lexeme::multilineComment_, lexer.lex());
    ASSERT_EQ(4, lexer.getCurrentLine());
    ASSERT_EQ(5, lexer.getCurrentRow());     // after "/**/"
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}

// Stars just before the closing '/' belong to the end of the comment: "**/" and "***/" close it. Stars followed by
// another character stay inside the comment.
TEST(CommentsLexerTest, StarsBeforeClosingSlashCloseTheComment) {
    std::string text = "/**/\n/* a **/\n/***/\n/* * a **b ***/";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::multilineComment_, "/**/"}
                                                        , {Lexer::Lexeme::new_line_, "\n"}
                                                        , {Lexer::Lexeme::multilineComment_, "/* a **/"}
                                                        , {Lexer::Lexeme::new_line_, "\n"}
                                                        , {Lexer::Lexeme::multilineComment_, "/***/"}
                                                        , {Lexer::Lexeme::new_line_, "\n"}
                                                        , {Lexer::Lexeme::multilineComment_, "/* * a **b ***/"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}
