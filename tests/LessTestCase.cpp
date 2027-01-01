// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlLessLexer.h>
#include <NlLessPushLexer.h>
#include <NlLessUnknownLexer.h>
#include <NlLessUnknownSkipOneLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// less(n) in a main-context action: the lexeme keeps its first n positions, the rest is lexed again.

namespace
{
    template <typename Lexer>
    using Lexemes = std::vector<std::pair<typename Lexer::Lexeme, std::string>>;

    // Lexes to the end of the input; returns each lexeme with its match string.
    template <typename Lexer>
    Lexemes<Lexer> lexAll(Lexer& lexer)
    {
        Lexemes<Lexer> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer::Lexeme::eof_; lex = lexer.lex())
        {
            EXPECT_EQ((int)lexer.getMatchString().size(), lexer.getMatchLength());
            lexemes.emplace_back(lex, lexer.getMatchString());
        }
        return lexemes;
    }

    template <typename Lexer>
    Lexemes<Lexer> lexAll(const std::string& text, bool crlf = false)
    {
        Lexer lexer(text, {.lineEnds = crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None});
        return lexAll(lexer);
    }

    using Less = NlLessLexer<std::string>;
    using L = Less::Lexeme;
}

// [0-9]+\.\. gives back the "..": the number is a lexeme of its own.
TEST(LessTest, GivesBackTheEndOfTheLexeme) {
    ASSERT_EQ((Lexemes<Less>{ {L::bound_, "1"}, {L::dots_, ".."}, {L::integer_, "2"} }), lexAll<Less>("1..2"));
    ASSERT_EQ((Lexemes<Less>{ {L::number_, "1.5"}, {L::semicolon_, ";"}, {L::bound_, "12"}, {L::dots_, ".."} }), lexAll<Less>("1.5;12.."));
}

TEST(LessTest, MatchStringAndLengthInTheAction) {
    std::string text = "123..";
    Less lexer(text);
    ASSERT_EQ(L::bound_, lexer.lex());
    ASSERT_EQ(3, lexer.getMatchLength());
    ASSERT_EQ("123", lexer.getMatchString());
    ASSERT_EQ(L::dots_, lexer.lex());
}

TEST(LessTest, WholeLengthGivesNothingBack) {
    ASSERT_EQ((Lexemes<Less>{ {L::equals_, "=="}, {L::integer_, "1"} }), lexAll<Less>("==1"));
}

// less(1) after a rule r/s: 's' is already given back, less shortens 'r'.
TEST(LessTest, AfterATrailingContext) {
    ASSERT_EQ((Lexemes<Less>{ {L::tag_, "#"}, {L::word_, "ab"}, {L::semicolon_, ";"} }), lexAll<Less>("#ab;"));
}

// [a-z\r]+\n gives back its line end: a whole "\r\n" with the option lineEnds = CrLf.
TEST(LessTest, GivesBackAWholeCrlf) {
    ASSERT_EQ((Lexemes<Less>{ {L::line_, "abc"}, {L::new_line_, "\r\n"} }), lexAll<Less>("abc\r\n", true));
    ASSERT_EQ((Lexemes<Less>{ {L::line_, "\r"}, {L::new_line_, "\r\n"} }), lexAll<Less>("\r\r\n", true));
}

TEST(LessTest, CutsBetweenCrAndLfWithoutTheOption) {
    ASSERT_EQ((Lexemes<Less>{ {L::line_, "abc\r"}, {L::new_line_, "\n"} }), lexAll<Less>("abc\r\n"));
    ASSERT_EQ((Lexemes<Less>{ {L::line_, "\r\r"}, {L::new_line_, "\n"} }), lexAll<Less>("\r\r\n"));
}

// The pushing rule /\* keeps "/*a": the rest of the comment is lexed again in the main context, and the letters
// counted by the pushed context stay counted.
TEST(LessTest, PushingRuleGivesBackTextOfThePushedContext) {
    using Lexer = NlLessPushLexer<std::string>;
    using P = Lexer::Lexeme;
    std::string text = "/*ab*/cd";
    Lexer lexer(text);
    ASSERT_EQ((Lexemes<Lexer>{ {P::_lexeme_1_, "/*a"}, {P::word_, "b"}, {P::close_, "*/"}, {P::word_, "cd"} }), lexAll(lexer));
    ASSERT_EQ(2, lexer.getLetters());
}

// The unknown action keeps the first character of the unknown text.
TEST(LessTest, InTheUnknownActionWithSkipAttempt) {
    using Lexer = NlLessUnknownLexer<std::string>;
    using U = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {U::unknown_, "a"}, {U::unknown_, "b"}, {U::unknown_, "c"}, {U::x_, "x"} }), lexAll<Lexer>("abcx"));
}

TEST(LessTest, InTheUnknownActionWithSkipOneChar) {
    using Lexer = NlLessUnknownSkipOneLexer<std::string>;
    using U = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {U::unknown_, "a"}, {U::unknown_, "b"}, {U::unknown_, "c"}, {U::x_, "x"} }), lexAll<Lexer>("abcx"));
}

// less(getMatchLength() + 1): nothing is given back, and the assert reports the misuse.
TEST(LessTest, TooLargeLengthIsClamped) {
#ifdef NDEBUG
    ASSERT_EQ((Lexemes<Less>{ {L::plus_, "++"}, {L::integer_, "1"} }), lexAll<Less>("++1"));
#else
    ASSERT_DEATH(lexAll<Less>("++1"), "n <= ");
#endif
}

// A lexeme of length 0 is applied: lex() would loop forever. Only the assert can be tested.
#ifndef NDEBUG
TEST(LessTest, ZeroLengthFailsAnAssert) {
    ASSERT_DEATH(lexAll<Less>("-"), "n > 0");
}

TEST(LessTest, CrlfRoundedToZeroLengthFailsAnAssert) {
    auto lexCutLineEnd = [](bool crlf)
        {
            std::string text = "\r\n";
            Less lexer(text, {.lineEnds = crlf ? Less::LineEnds::CrLf : Less::LineEnds::None});
            lexer.cutLineEnds(1);
            return lexAll(lexer);
        };
    ASSERT_DEATH(lexCutLineEnd(true), "n > 0");
    // without the option, the rule [a-z\r]+\n keeps "\r", and the line end is "\n" alone: less(1) keeps it
    ASSERT_EQ((Lexemes<Less>{ {L::line_, "\r"}, {L::new_line_, "\n"} }), lexCutLineEnd(false));
}

TEST(LessTest, PushedContextActionFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlLessPushLexer<std::string>>("/*!*/"), "_nl_inOnMatch");
}
#endif
