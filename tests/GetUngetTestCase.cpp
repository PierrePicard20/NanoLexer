// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlRawStringLexer.h>
#include <NlJsRegexLexer.h>
#include <NlGetPushLexer.h>
#include <NlGetUnknownLexer.h>
#include <NlGetUnknownSkipOneLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// get() and unget() in a main-context action: the action reads past its match, and gives characters back.

namespace
{
    template <typename Kind>
    using Tokens = std::vector<std::pair<Kind, std::string>>;

    // Lexes a lexer of %type Token up to its end token; returns each token with its text.
    template <typename Lexer, typename Kind>
    Tokens<Kind> lexTokens(const std::string& text, bool crlf = false)
    {
        Lexer lexer(text, {.lineEnds = crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None});
        Tokens<Kind> tokens;
        for (auto token = lexer.lex(); token.kind != Kind::end; token = lexer.lex())
        {
            EXPECT_EQ(token.text, lexer.getMatchString());
            tokens.emplace_back(token.kind, token.text);
        }
        return tokens;
    }

    template <typename Lexer>
    using Lexemes = std::vector<std::pair<typename Lexer::Lexeme, std::string>>;

    // Lexes to the end of the input; returns each lexeme with its match string, which includes what get() read.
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
    Lexemes<Lexer> lexAll(const std::string& text)
    {
        Lexer lexer(text);
        return lexAll(lexer);
    }

    using R = NlRawStringKind;
    Tokens<R> lexRaw(const std::string& text, bool crlf = false)
    {
        return lexTokens<NlRawStringLexer<std::string>, R>(text, crlf);
    }

    using J = NlJsRegexKind;
    Tokens<J> lexJs(const std::string& text)
    {
        return lexTokens<NlJsRegexLexer<std::string>, J>(text);
    }
}

// R"x(a)y")x": ")y\"" closes a raw string of delimiter y, not this one.
TEST(GetUngetTest, RawStringReadsUpToItsOwnDelimiter) {
    ASSERT_EQ((Tokens<R>{ {R::word, "a"}, {R::raw, "R\"x(a)y\")x\""}, {R::word, "b"} }), lexRaw("a R\"x(a)y\")x\" b"));
}

TEST(GetUngetTest, RawStringWithAnEmptyDelimiter) {
    ASSERT_EQ((Tokens<R>{ {R::raw, "R\"()\""}, {R::word, "b"} }), lexRaw("R\"()\"b"));
}

// The action gives back everything it read: the text after R"x( is lexed again.
TEST(GetUngetTest, UnterminatedRawStringGivesEverythingBack) {
    ASSERT_EQ((Tokens<R>{ {R::unterminated, "R\"x("}, {R::word, "ab"}, {R::word, "cd"} }), lexRaw("R\"x(ab cd"));
}

// With the option lineEnds = CrLf, get() reads "\r\n" as one character, and unget() gives it back whole.
TEST(GetUngetTest, RawStringWithCrlf) {
    ASSERT_EQ((Tokens<R>{ {R::raw, "R\"x(a\r\nb)x\""}, {R::word, "c"} }), lexRaw("R\"x(a\r\nb)x\" c", true));
    ASSERT_EQ((Tokens<R>{ {R::unterminated, "R\"x("}, {R::word, "a"}, {R::word, "b"} }), lexRaw("R\"x(a\r\nb", true));
}

TEST(GetUngetTest, JsSlashAfterAnOperandIsADivision) {
    ASSERT_EQ((Tokens<J>{ {J::identifier, "a"}, {J::division, "/"}, {J::identifier, "b"}, {J::division, "/"}, {J::identifier, "c"} }),
        lexJs("a / b / c"));
}

TEST(GetUngetTest, JsSlashAfterAnOperatorStartsARegex) {
    ASSERT_EQ((Tokens<J>{ {J::identifier, "a"}, {J::operator_, "="}, {J::regex, "/b[/]\\/c/"}, {J::operator_, ";"}, {J::identifier, "d"} }),
        lexJs("a = /b[/]\\/c/ ; d"));
}

// No closing '/' before the line end: the action gives back what it read with less(1).
TEST(GetUngetTest, JsRegexStopsAtALineEnd) {
    ASSERT_EQ((Tokens<J>{ {J::identifier, "a"}, {J::operator_, "="}, {J::division, "/"}, {J::identifier, "b"}, {J::identifier, "c"} }),
        lexJs("a = /b\nc"));
}

// The action of the pushing rule \< runs after the pushed context has popped: it reads the character after the '>'.
TEST(GetUngetTest, InTheActionOfAPushingRule) {
    using Lexer = NlGetPushLexer<std::string>;
    using P = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {P::_lexeme_1_, "<ab>!"}, {P::word_, "c"} }), lexAll<Lexer>("<ab>!c"));
    ASSERT_EQ((Lexemes<Lexer>{ {P::_lexeme_1_, "<ab>"}, {P::word_, "c"} }), lexAll<Lexer>("<ab>c"));
    ASSERT_EQ((Lexemes<Lexer>{ {P::_lexeme_1_, "<ab>"} }), lexAll<Lexer>("<ab>"));
}

// The unknown action extends the unknown text up to the next space, whatever the recovery read.
TEST(GetUngetTest, InTheUnknownActionWithSkipAttempt) {
    using Lexer = NlGetUnknownLexer<std::string>;
    using U = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {U::unknown_, "abcx"}, {U::y_, "y"}, {U::unknown_, "ab"} }), lexAll<Lexer>("abcx y ab"));
}

TEST(GetUngetTest, InTheUnknownActionWithSkipOneChar) {
    using Lexer = NlGetUnknownSkipOneLexer<std::string>;
    using U = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {U::unknown_, "abcx"}, {U::y_, "y"}, {U::unknown_, "ab"} }), lexAll<Lexer>("abcx y ab"));
}

#ifndef NDEBUG
// In a pushed context, the generated code may already have read past the match: get() there fails an assert.
TEST(GetUngetTest, PushedContextActionFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlGetPushLexer<std::string>>("<a12>"), "_nl_inOnMatch");
}

// The eof action is not a main-context action: get() there fails an assert.
TEST(GetUngetTest, EofActionFailsAnAssert) {
    auto lexGetAtEnd = []()
        {
            std::string text = "a";
            NlGetPushLexer<std::string> lexer(text);
            lexer.callGetAtEnd();
            return lexAll(lexer);
        };
    ASSERT_DEATH(lexGetAtEnd(), "_nl_inOnMatch");
}

// The action of \- gives back two characters of a lexeme of one.
TEST(GetUngetTest, UngetBeforeTheLexemeFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlGetPushLexer<std::string>>("-"), "before the beginning of the lexeme");
}

// The action of \+ leaves the lexeme empty: lex() would loop forever.
TEST(GetUngetTest, EmptyLexemeFailsAnAssert) {
    ASSERT_DEATH(lexAll<NlGetPushLexer<std::string>>("+"), "empty lexeme");
}
#endif
