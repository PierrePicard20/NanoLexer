// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include <CppLexer.h>
#include "checkLexemes.h"

using namespace NanoLexer;
using Lexer = CppLexer<std::string>;


TEST(CppLexerTest, TestBacktrack) {
    // that text has an incorrect syntax, but is lexicaly correct.
    std::string text = "/*test";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {(Lexer::Lexeme)95, "/"}
                                                        , {(Lexer::Lexeme)94, "*"}
                                                        , {Lexer::Lexeme::identifier_, "test"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

TEST(CppLexerTest, TestKeywordsAndIds) {
    // first and last keyword (let's check that they will not be matched as identifiers)
    std::string text = "alignas throw hello";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::alignas_, "alignas"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::throw_, "throw"}
                                                        , {Lexer::Lexeme::whitespace_, " "}
                                                        , {Lexer::Lexeme::identifier_, "hello"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}

// Stars just before the closing '/' belong to the end of the comment: "**/" and "***/" close it, and the character
// that ends a match inside the comment is not matched again.
TEST(CppLexerTest, StarsBeforeClosingSlashCloseTheComment) {
    std::string text = "/* a **b **/x/***/";

    std::vector<Token<Lexer::Lexeme>> expectedLexemes = { {Lexer::Lexeme::multilineComment_, "/* a **b **/"}
                                                        , {Lexer::Lexeme::identifier_, "x"}
                                                        , {Lexer::Lexeme::multilineComment_, "/***/"} };
    checkLexemes<Lexer, Lexer::Lexeme>(text, expectedLexemes);
}
