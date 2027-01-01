// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlLineStartLexer.h>
#include <NlLineStartOnlyLexer.h>
#include <NlLineStartOnlySkipOneLexer.h>
#include <NlLineStartLoopLexer.h>
#include <NlLineStartStarLexer.h>
#include <NlLineStartContextsLexer.h>
#include <NlStarLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Rules ^r: the match of the rule must start at the beginning of the input or just after a '\n'.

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
            lexemes.emplace_back(lex, lexer.getMatchString());
        return lexemes;
    }

    template <typename Lexer>
    Lexemes<Lexer> lexAll(const std::string& text, bool crlf = false)
    {
        Lexer lexer(text, {.lineEnds = crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None});
        return lexAll(lexer);
    }

    using Main = NlLineStartLexer<std::string>;
    using L = Main::Lexeme;
    using Contexts = NlLineStartContextsLexer<std::string>;
    using C = Contexts::Lexeme;

    // The lexemes of NlLineStartContexts.nl and the actions run in its pushed contexts.
    void checkContexts(const std::string& text, const Lexemes<Contexts>& lexemes, const std::string& log, bool crlf = false)
    {
        Contexts lexer(text, {.lineEnds = crlf ? Contexts::LineEnds::CrLf : Contexts::LineEnds::None});
        EXPECT_EQ(lexemes, lexAll(lexer)) << text;
        EXPECT_EQ(log, lexer.getLog()) << text;
    }
}

TEST(LineStartAnchorTest, MatchesOnlyAtTheBeginningOfALine) {
    ASSERT_EQ((Lexemes<Main>{ {L::directive_, "#if"}, {L::blank_, " "}, {L::text_, "#if"}, {L::new_line_, "\n"}, {L::directive_, "#if"} }),
              lexAll<Main>("#if #if\n#if"));
    ASSERT_EQ((Lexemes<Main>{ {L::text_, "#if#"}, {L::new_line_, "\n"}, {L::new_line_, "\n"}, {L::directive_, "#a"} }), lexAll<Main>("#if#\n\n#a"));   // longest match
    ASSERT_EQ((Lexemes<Main>{ {L::mark_, ":"}, {L::punct_, ":"}, {L::new_line_, "\n"}, {L::mark_, ";"}, {L::punct_, ";"} }), lexAll<Main>("::\n;;"));
}

TEST(LineStartAnchorTest, WithTrailingContextAndLineEnd) {
    ASSERT_EQ((Lexemes<Main>{ {L::heading_, "=="}, {L::text_, "a"}, {L::punct_, "="}, {L::text_, "a"} }), lexAll<Main>("==a=a"));
    ASSERT_EQ((Lexemes<Main>{ {L::rule_mark_, "-"}, {L::punct_, "-"}, {L::punct_, "-"}, {L::new_line_, "\n"}, {L::rule_mark_, "-"}, {L::punct_, "-"} }), lexAll<Main>("---\n--"));
    ASSERT_EQ((Lexemes<Main>{ {L::percent_line_, "%"}, {L::new_line_, "\n"}, {L::blank_, " "}, {L::punct_, "%"}, {L::new_line_, "\n"}, {L::percent_line_, "%"} }),
              lexAll<Main>("%\n %\n%"));
}

// the '\n' given back by a rule r$ is read again before the next line
TEST(LineStartAnchorTest, AfterALineEndGivenBack) {
    ASSERT_EQ((Lexemes<Main>{ {L::last_, "+a"}, {L::new_line_, "\n"}, {L::directive_, "#b"} }), lexAll<Main>("+a\n#b"));
}

TEST(LineStartAnchorTest, CrLfLineEnd) {
    ASSERT_EQ((Lexemes<Main>{ {L::last_, "+a"}, {L::new_line_, "\r\n"}, {L::directive_, "#b"} }), lexAll<Main>("+a\r\n#b", true));
    ASSERT_EQ((Lexemes<Main>{ {L::unknown_, "\r"}, {L::text_, "#b"} }), lexAll<Main>("\r#b", true));   // a lone '\r' is no line end
    checkContexts("/*\r\n*a\r\n.", { {C::comment_, "/*\r\n*a\r\n."} }, "star:/*\r\n*a|dot:/*\r\n*a\r\n.|", true);
}

// Only rules ^r: nothing matches in the middle of a line. This is unknown text, not the end of the input.
TEST(LineStartAnchorTest, OnlyAnchoredRules) {
    using Only = NlLineStartOnlyLexer<std::string>;
    using O = Only::Lexeme;
    ASSERT_EQ((Lexemes<Only>{ {O::a_, "a"}, {O::unknown_, "a"} }), lexAll<Only>("aa"));
    ASSERT_EQ((Lexemes<Only>{ {O::a_, "a"}, {O::unknown_, "\n"}, {O::a_, "a"} }), lexAll<Only>("a\na"));
    ASSERT_EQ((Lexemes<Only>{ {O::unknown_, "b"}, {O::unknown_, "a"} }), lexAll<Only>("ba"));
    ASSERT_EQ((Lexemes<Only>{}), lexAll<Only>(""));
}

TEST(LineStartAnchorTest, AfterUnknownTextOfOneCharacter) {
    using One = NlLineStartOnlySkipOneLexer<std::string>;
    using O = One::Lexeme;
    ASSERT_EQ((Lexemes<One>{ {O::unknown_, "\n"}, {O::unknown_, "b"}, {O::unknown_, "a"}, {O::unknown_, "\n"}, {O::a_, "a"} }), lexAll<One>("\nba\na"));
    ASSERT_EQ((Lexemes<One>{ {O::unknown_, "\r\n"}, {O::a_, "a"} }), lexAll<One>("\r\na", true));
}

// The automaton comes back to its initial state after "ab": the beginning of a line is not tested again.
TEST(LineStartAnchorTest, BackToTheInitialStateInsideAMatch) {
    using Loop = NlLineStartLoopLexer<std::string>;
    using O = Loop::Lexeme;
    ASSERT_EQ((Lexemes<Loop>{ {O::loop_, "ababc"}, {O::unknown_, "a"}, {O::unknown_, "b"}, {O::unknown_, "c"} }), lexAll<Loop>("ababcabc"));
    checkContexts("<\nababc", { {C::loop_, "<\nababc"} }, "loop:<\nababc|");
    checkContexts("<c", { {C::unknown_, "<c"} }, "");
    // beside plain rules, and with the beginning of the match recorded for another rule
    checkContexts("{\n-xyxyz-xyz}", { {C::keep_, "{\n-xyxyz-xyz}"} }, "loop:{\n-xyxyz|");
}

TEST(LineStartAnchorTest, PushedContext) {
    // the text that opened the context is not a line end (the action of "^\*" sees the character that ended its match)
    checkContexts("/**a*\n**b\n.", { {C::comment_, "/**a*\n**b\n."} }, "star:/**a*\n**|dot:/**a*\n**b\n.|");
    checkContexts("/*.*/a", { {C::comment_, "/*.*/"}, {C::word_, "a"} }, "");
    // "[a-z]+" ends on the '\n' or on '!', read again by the next match
    checkContexts("/*a!\n!\n==b=c\n.", { {C::comment_, "/*a!\n!\n==b=c\n."} }, "bang_line:/*a!\n!|heading:/*a!\n!\n==|dot:/*a!\n!\n==b=c\n.|");
    // back from a context pushed by this one
    checkContexts("/*\n[\nx", { {C::unknown_, "/*\n[\nx"} }, "x:/*\n[\nx|fail:/*\n[\nx|");
    checkContexts("/*\n[\n]*\n.", { {C::comment_, "/*\n[\n]*\n."} }, "pushed:/*\n[\n]|dot:/*\n[\n]*\n.|");
}

// "^a/b+" keeps 'a' from the beginning of its match
TEST(LineStartAnchorTest, PushedContextWithKeptLength) {
    checkContexts("{ab\nabb\nc}", { {C::keep_, "{ab\nabb\nc}"} }, "letters:{ab\n|a:{ab\na|letters:{ab\nabb\n|letters:{ab\nabb\nc}|");
}

TEST(LineStartAnchorTest, OnlyAnchoredRulesInPushedContext) {
    checkContexts("[\n]a", { {C::only_, "[\n]"}, {C::word_, "a"} }, "");
    checkContexts("[]a", { {C::unknown_, "[]"}, {C::word_, "a"} }, "fail:[]|");
    checkContexts("[\nxx", { {C::unknown_, "[\nxx"} }, "x:[\nx|fail:[\nxx|");
}

TEST(LineStartAnchorTest, PushingRuleOfTheMainContext) {
    checkContexts(">)\n>)", { {C::quote_, ">)"}, {C::new_line_, "\n"}, {C::quote_, ">)"} }, "");
    checkContexts("a>", { {C::word_, "a"}, {C::unknown_, ">"} }, "");
}

// A rule that can match the empty text: its first characters and the next ones lead to the same positions.
TEST(NullableRuleTest, MatchesAtLeastOneCharacter) {
    using Star = NlStarLexer<std::string>;
    ASSERT_EQ((Lexemes<Star>{ {Star::Lexeme::a_, "aaa"} }), lexAll<Star>("aaa"));
    ASSERT_EQ((Lexemes<Star>{ {Star::Lexeme::unknown_, "b"}, {Star::Lexeme::a_, "a"} }), lexAll<Star>("ba"));
    ASSERT_EQ((Lexemes<Star>{}), lexAll<Star>(""));

    using LineStar = NlLineStartStarLexer<std::string>;
    using O = LineStar::Lexeme;
    ASSERT_EQ((Lexemes<LineStar>{ {O::hash_, "#"}, {O::word_, "ab"}, {O::unknown_, "#"}, {O::word_, "c"} }), lexAll<LineStar>("#ab#c"));
}

TEST(NullableRuleTest, PushedContext) {
    checkContexts("(xx)", { {C::star_, "(xx)"} }, "x:(xx)|");
    checkContexts("()", { {C::star_, "()"} }, "");
}
