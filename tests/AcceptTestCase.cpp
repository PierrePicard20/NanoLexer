// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlAcceptJsRegexLexer.h>
#include <NlAcceptUnknownLexer.h>
#include <NlAcceptUnknownSkipOneLexer.h>
#include <NlAcceptPushLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Declared lexemes (%lexeme), and accept() in a main-context action: the action reports another lexeme than its rule.

namespace
{
    template <typename Lexer>
    using Lexemes = std::vector<std::pair<typename Lexer::Lexeme, std::string>>;

    // Lexes to the end of the input; returns each lexeme with its match string. getAcceptedLexeme() must agree with
    // the value returned by lex().
    template <typename Lexer>
    Lexemes<Lexer> lexAll(Lexer& lexer)
    {
        Lexemes<Lexer> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer::Lexeme::eof_; lex = lexer.lex())
        {
            EXPECT_EQ(lex, lexer.getAcceptedLexeme());
            lexemes.emplace_back(lex, lexer.getMatchString());
        }
        return lexemes;
    }

    template <typename Lexer>
    Lexemes<Lexer> lexAll(const std::string& text)
    {
        Lexer lexer(text);
        return lexAll(lexer);
    }

    using Js = NlAcceptJsRegexLexer<std::string>;
    using J = Js::Lexeme;
}

TEST(AcceptTest, JsRegexIsTheDeclaredLexeme) {
    ASSERT_EQ((Lexemes<Js>{ {J::id_, "a"}, {J::op_, "="}, {J::regex_, "/b/"}, {J::op_, ";"}, {J::id_, "c"}, {J::slash_, "/"}, {J::id_, "d"} }),
        lexAll<Js>("a = /b/ ; c / d"));
}

// the declared lexeme follows the lexemes of the rules, whose ids do not change
TEST(AcceptTest, DeclaredLexemeNameAndExpression) {
    std::string text;
    Js lexer(text);
    ASSERT_STREQ("regex", lexer.getLexemeName(J::regex_));
    ASSERT_STREQ("<DECLARED>", lexer.getLexemeExpression(J::regex_));
    ASSERT_EQ(3, (int)J::slash_);
    ASSERT_EQ((int)J::_lexeme_4_ + 1, (int)J::regex_);
}

// The unknown action reclassifies a digit; '#' is made unknown by its rule, without running the unknown action.
TEST(AcceptTest, InTheUnknownActionWithSkipAttempt) {
    using Lexer = NlAcceptUnknownLexer<std::string>;
    using U = Lexer::Lexeme;
    std::string text = "12#3 abcd x";
    Lexer lexer(text);
    ASSERT_EQ((Lexemes<Lexer>{ {U::digit_, "1"}, {U::digit_, "2"}, {U::unknown_, "#"}, {U::digit_, "3"}, {U::abcd_, "abcd"}, {U::unknown_, "x"} }),
        lexAll(lexer));
    ASSERT_EQ(4, lexer.getUnknownActions());
}

TEST(AcceptTest, InTheUnknownActionWithSkipOneChar) {
    using Lexer = NlAcceptUnknownSkipOneLexer<std::string>;
    using U = Lexer::Lexeme;
    std::string text = "12#3 abcd x";
    Lexer lexer(text);
    ASSERT_EQ((Lexemes<Lexer>{ {U::digit_, "1"}, {U::digit_, "2"}, {U::unknown_, "#"}, {U::digit_, "3"}, {U::abcd_, "abcd"}, {U::unknown_, "x"} }),
        lexAll(lexer));
    ASSERT_EQ(4, lexer.getUnknownActions());
}

#ifndef NDEBUG
TEST(AcceptTest, EofFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlAcceptPushLexer<std::string>>("ab eof"), "l != Lexeme::eof_");
}

// a pushed-context action runs while the main context is still matching
TEST(AcceptTest, PushedContextActionFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlAcceptPushLexer<std::string>>("/*a*/"), "_nl_inOnMatch");
}
#endif
