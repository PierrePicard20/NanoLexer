// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include <NlOctalLexer.h>
#include <NlOctalClassLexer.h>
#include "LexerFixture.h"
#include "checkLexemes.h"
#include "expressionError.h"
#include "../include/NanoLexer.h"

using namespace NanoLexer;

// '\' followed by 1 to 3 octal digits is the character with that octal value, at most \377: outside quotes, between
// quotes and inside brackets.

TEST_F(LexerFixture, OctalEscape) {
    ASSERT_EQ("s0:0->accept 1;\n", generateDebugStr({ "\\0" }));
    ASSERT_EQ("s0:'\\n'->accept 1;\n", generateDebugStr({ "\\12" }));
    ASSERT_EQ("s0:'A'->accept 1;\n", generateDebugStr({ "\\101" }));
    ASSERT_EQ("s0:183->accept 1;\n", generateDebugStr({ "\\267" }));
    ASSERT_EQ("s0:255->accept 1;\n", generateDebugStr({ "\\377" }));
    ASSERT_EQ("s0:'A'->s1;\ns1:'A'->s1;else->accept 1;\n", generateDebugStr({ "\\101+" }));     // one character
}

// the longest run of octal digits, up to three
TEST_F(LexerFixture, OctalEscapeTakesUpToThreeDigits) {
    ASSERT_EQ("s0:'S'->s1;\ns1:'4'->accept 1;\n", generateDebugStr({ "\\1234" }));
    ASSERT_EQ("s0:0->s1;\ns1:'8'->accept 1;\n", generateDebugStr({ "\\08" }));
    ASSERT_EQ("s0:1->s1;\ns1:'8'->accept 1;\n", generateDebugStr({ "\\018" }));
}

TEST_F(LexerFixture, OctalEscapeBetweenQuotes) {
    ASSERT_EQ("s0:0->accept 1;\n", generateDebugStr({ "\"\\0\"" }));
    ASSERT_EQ("s0:'A'->accept 1;\n", generateDebugStr({ "\"\\101\"" }));
    ASSERT_EQ("s0:'S'->s1;\ns1:'4'->accept 1;\n", generateDebugStr({ "\"\\1234\"" }));
}

TEST_F(LexerFixture, OctalEscapeInsideBrackets) {
    ASSERT_EQ("s0:[0-31]->accept 1;\n", generateDebugStr({ "[\\0-\\37]" }));
    ASSERT_EQ("s0:['A'-'Z']->accept 1;\n", generateDebugStr({ "[\\101-\\132]" }));
}

TEST_F(LexerFixture, OctalEscapeInCaseInsensitiveGroup) {
    ASSERT_EQ("s0:{'A','a'}->accept 1;\n", generateDebugStr({ "(?i:\\101)" }));
}

// \8 and \9 are the digits, and an escaped backslash starts no octal escape
TEST_F(LexerFixture, NotAnOctalEscape) {
    ASSERT_EQ("s0:'8'->accept 1;\n", generateDebugStr({ "\\8" }));
    ASSERT_EQ("s0:'9'->accept 1;\n", generateDebugStr({ "\\9" }));
    ASSERT_EQ("s0:'\\\\'->s1;\ns1:'0'->accept 1;\n", generateDebugStr({ "\\\\0" }));

    LexerGenerator generator("test");
    generator.addVerbatimExpression("\\0", "v");
    generator.generateLexer();
    ASSERT_EQ("s0:'\\\\'->s1;\ns1:'0'->accept 1;\n", generator.getDebugString());
}

namespace
{
    // The first lexeme of 'text'.
    template <typename Lexer>
    typename Lexer::Lexeme firstLexeme(const auto& text)
    {
        Lexer lexer(text);
        return lexer.lex();
    }
}

// NlOctal.nl: one rule per octal escape, each matching its character.
TEST(OctalEscapeMatchTest, MatchesItsCharacter) {
    using Lexer = NlOctalLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>(std::string("\0\nAS4\xC2\xB7\xC3\xBF" "89", 11), {
        {L::nul_, std::string("\0", 1)}, {L::newline_, "\n"}, {L::letter_a_, "A"}, {L::s_four_, "S4"},
        {L::middle_dot_, "\xC2\xB7"}, {L::y_diaeresis_, "\xC3\xBF"}, {L::eight_, "8"}, {L::nine_, "9"} });
}

// The digits of an escape are not text.
TEST(OctalEscapeMatchTest, DoesNotMatchItsDigits) {
    using Lexer = NlOctalLexer<std::string>;
    using L = Lexer::Lexeme;
    for (const std::string text : { "0", "12", "101", "267", "377", "S" })
        ASSERT_EQ(L::unknown_, firstLexeme<Lexer>(text)) << text;
}

// The value is a code point.
TEST(OctalEscapeMatchTest, MatchesCodePoints) {
    using Lexer = NlOctalLexer<std::u32string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ(L::middle_dot_, firstLexeme<Lexer>(std::u32string(U"\u00B7")));
    ASSERT_EQ(L::y_diaeresis_, firstLexeme<Lexer>(std::u32string(U"\u00FF")));
    ASSERT_EQ(L::unknown_, firstLexeme<Lexer>(std::u32string(U"267")));
}

// NlOctalClass.nl: interval bounds, and an escape between quotes.
TEST(OctalEscapeMatchTest, MatchesInsideBracketsAndQuotes) {
    using Lexer = NlOctalClassLexer<std::string>;
    using L = Lexer::Lexeme;
    for (const char c : { '\0', '\x10', '\x1F' })
        ASSERT_EQ(L::control_, firstLexeme<Lexer>(std::string(1, c))) << (int)c;
    for (const std::string text : { " ", "0", "3", "7", "101" })
        ASSERT_EQ(L::unknown_, firstLexeme<Lexer>(text)) << text;
    ASSERT_EQ(L::quoted_a_, firstLexeme<Lexer>(std::string("A")));
}

// An octal escape above \377 is one invalid escape, not a shorter one followed by a digit.
TEST(OctalEscapeErrorTest, AboveOneByte) {
    const std::string error = "Invalid octal escape (at most \\377) at row ";
    ASSERT_EQ(error + "2 in expression 'e'", expressionError("a\\400"));
    ASSERT_EQ(error + "2 in expression 'e'", expressionError("a\\777"));
    ASSERT_EQ(error + "2 in expression 'e'", expressionError("\"\\400\""));
    ASSERT_EQ(error + "2 in expression 'e'", expressionError("[\\400]"));
    ASSERT_EQ(error + "4 in expression 'e'", expressionError("[\\0-\\400]"));
}
