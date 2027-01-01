// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <MainRollbackFailureLexer.h>
#include <NlMainRollbackLexer.h>
#include <NlMainRollbackListLexer.h>
#include <NlMainRollbackSkipOneLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Rollback of the main context to a pushing rule: when a longer match fails, the lexer goes back to the last complete
// match, and pushes the context of its rule (the late push). In "<!a>", the lexer reads "<!" hoping for "<!--", finds
// "a", goes back to "<", and the pushed context Tag reads "!a>".
// The lexer is described in nl/NlMainRollback.nl.

namespace
{
    using Lexer = NlMainRollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    using Lexemes = std::vector<std::pair<L, std::string>>;

    struct Result
    {
        Lexemes     lexemes;    // each lexeme with its text
        int         letters;    // letters read by the pushed contexts, a rollback excluding those it gives back
    };

    Result lex(const std::string& text, Lexer::Options options = {})
    {
        Lexer lexer(text, options);
        Result result;
        for (auto lexeme = lexer.lex(); lexeme != L::eof_; lexeme = lexer.lex())
            result.lexemes.emplace_back(lexeme, lexer.getMatchString());
        result.letters = lexer.getLetters();
        return result;
    }

    void expectLexemes(const std::string& text, const Lexemes& lexemes, Lexer::Options options = {})
    {
        EXPECT_EQ(lexemes, lex(text, options).lexemes) << "text: " << text;
    }

    void expectOneLexeme(L lexeme, const std::string& text, Lexer::Options options = {})
    {
        expectLexemes(text, { {lexeme, text} }, options);
    }
}

TEST(MainRollbackTest, FailedLongerMatchGoesBackToThePushingRule) {
    expectOneLexeme(L::tag_, "<!a>");       // not "<!--"
    expectOneLexeme(L::tag_, "<<a;");       // not "<<<"
}

TEST(MainRollbackTest, EndOfInputEndsTheLongerMatch) {
    expectOneLexeme(L::tag_, "<;");         // not "<;b"
}

// The number "1" is an accept, but the match "1." of the pushing rule is longer.
TEST(MainRollbackTest, PushingRuleWinsOverAnEarlierAccept) {
    expectOneLexeme(L::item_, "1..a;");     // not "1..5"
}

TEST(MainRollbackTest, LongerMatchWinsWhenItSucceeds) {
    expectOneLexeme(L::comment_start_, "<!--");
    expectOneLexeme(L::here_string_, "<<<");
    expectOneLexeme(L::range_, "1..5");
}

// "<=" is an accept later than "<": the failed arrow "<==" goes back to it, though Tag could read "==a>".
// "<~" is not a match: the failed arrow "<~=" goes back to "<".
TEST(MainRollbackTest, LaterAcceptWinsOverThePushingRule) {
    expectOneLexeme(L::arrow_, "<==>");
    expectLexemes("<==a>", { {L::less_equal_, "<="}, {L::punctuation_, "="}, {L::word_, "a"}, {L::punctuation_, ">"} });
    expectOneLexeme(L::tag_, "<~=a>");
}

// "<:-*" and "<*" both wait for ")", in the same state of the automaton. The first goes back to the accept "<:", the
// second to the pushing rule "<".
TEST(MainRollbackTest, LaterAcceptWinsWhenTheLongerMatchesHaveTheSameEnd) {
    expectOneLexeme(L::smiley_kiss_, "<:-*)");
    expectLexemes("<:-*a>", { {L::digraph_, "<:"}, {L::punctuation_, "-"}, {L::punctuation_, "*"}, {L::word_, "a"}, {L::punctuation_, ">"} });
    expectOneLexeme(L::tag_, "<*a>");
}

// Item reads ".a" then fails at the "?": back to the number "1". The letter counted by Item is uncounted.
TEST(MainRollbackTest, FailedLatePushGoesBackToTheLastAccept) {
    auto result = lex("1..a?");
    EXPECT_EQ((Lexemes{ {L::number_, "1"}, {L::punctuation_, "."}, {L::punctuation_, "."}, {L::word_, "a"}, {L::punctuation_, "?"} }), result.lexemes);
    EXPECT_EQ(0, result.letters);
}

// The timestamp "<12:3" fails at the "?", but Tag fails before, at the "1": the unknown text ends there.
TEST(MainRollbackTest, UnknownTextEndsWhereTheLatePushFails) {
    expectLexemes("<12?", { {L::unknown_, "<1"}, {L::number_, "2"}, {L::punctuation_, "?"} });
}

TEST(MainRollbackTest, UnknownTextKeepsTheEffectsOfTheLatePush) {
    auto result = lex("<!a?");
    EXPECT_EQ((Lexemes{ {L::unknown_, "<!a?"} }), result.lexemes);
    EXPECT_EQ(1, result.letters);
}

// Back to "<%", which pushes Code. Code cannot read ">". The shorter "<" is not tried, though Tag could read "%-a>".
TEST(MainRollbackTest, OnlyTheLongestPushingRuleIsTried) {
    expectOneLexeme(L::code_comment_, "<%--");
    expectOneLexeme(L::code_, "<%-a%>");
    expectOneLexeme(L::unknown_, "<%-a>");
}

// "f" is a call when "(" follows. Arguments starts at the "(", which is not part of the match.
TEST(MainRollbackTest, GoesBackToTheEndOfRWhenSHasAFixedLength) {
    expectOneLexeme(L::function_type_, "f(*)");
    expectOneLexeme(L::call_, "f(*a)");
}

// The late push starts at the end of the accepted word "f": its effects are undone all the same.
TEST(MainRollbackTest, FailedLatePushOfARuleWithTrailingContextGoesBackToTheLastAccept) {
    auto result = lex("f(*a?");
    EXPECT_EQ((Lexemes{ {L::word_, "f"}, {L::punctuation_, "("}, {L::punctuation_, "*"}, {L::word_, "a"}, {L::punctuation_, "?"} }), result.lexemes);
    EXPECT_EQ(0, result.letters);
}

// "@" is a mention when a name follows. Mention reads the name, then ":".
TEST(MainRollbackTest, GoesBackToTheEndOfRWhenOnlyRHasAFixedLength) {
    expectOneLexeme(L::qualified_name_, "@bob:c");
    expectOneLexeme(L::mention_, "@bob:");
    auto result = lex("@bob:?");
    EXPECT_EQ((Lexemes{ {L::mention_, "@bob:"}, {L::punctuation_, "?"} }), result.lexemes);
    EXPECT_EQ(3, result.letters);
}

TEST(MainRollbackTest, PushingRuleAtTheBeginningOfALine) {
    expectOneLexeme(L::separator_, "---");
    expectOneLexeme(L::bullet_, "--a;");
    expectLexemes("a\n--b;", { {L::word_, "a"}, {L::line_end_, "\n"}, {L::bullet_, "--b;"} });
    // not at the beginning of a line
    expectLexemes("a--b;", { {L::word_, "a"}, {L::punctuation_, "-"}, {L::punctuation_, "-"}, {L::word_, "b"}, {L::punctuation_, ";"} });
}

// The characters given back may cover several positions.
TEST(MainRollbackTest, GivesBackAWholeUtf8Sequence) {
    const std::string arrow = "\xE2\x86\x92";   // U+2192, three bytes in UTF-8
    expectOneLexeme(L::link_, "<" + arrow + "5");
    expectOneLexeme(L::tag_, "<" + arrow + "a>");
}

TEST(MainRollbackTest, GivesBackAWholeCrlf) {
    const Lexer::Options crlf{ .lineEnds = Lexer::LineEnds::CrLf };
    expectOneLexeme(L::numbered_line_, "<\r\n5", crlf);
    expectOneLexeme(L::tag_, "<\r\na>", crlf);
}

// nl/NlMainRollbackSkipOne.nl: the unknown text is its first character only, and the rest is read again.
TEST(MainRollbackTest, FailedLatePushWithTheRecoverySkipOneChar) {
    using SkipOne = NlMainRollbackSkipOneLexer<std::string>;
    using S = SkipOne::Lexeme;
    std::string text = "<!a?";
    SkipOne lexer(text);
    std::vector<std::pair<S, std::string>> lexemes;
    for (auto lexeme = lexer.lex(); lexeme != S::eof_; lexeme = lexer.lex())
        lexemes.emplace_back(lexeme, lexer.getMatchString());
    EXPECT_EQ((std::vector<std::pair<S, std::string>>{ {S::unknown_, "<"}, {S::punctuation_, "!"}, {S::word_, "a"}, {S::punctuation_, "?"} }), lexemes);
    EXPECT_EQ(0, lexer.getLetters());
}

// nl/NlMainRollbackList.nl: the quantity "1,2kg;" is a list of digits, then a unit read by the pushed context.
// After a ",", the automaton is back in its initial state, inside the match: the end of the input there ends the match,
// and is the end of the lexer only when nothing has been read.
TEST(MainRollbackTest, MatchGoingBackToTheInitialState) {
    using List = NlMainRollbackListLexer<std::string>;
    using Q = List::Lexeme;
    auto firstLexeme = [](const std::string& text) {
        List lexer(text);
        auto lexeme = lexer.lex();
        return std::pair<Q, std::string>(lexeme, lexer.getMatchString());
    };
    EXPECT_EQ(std::pair(Q::quantity_, std::string("1,2kg;")), firstLexeme("1,2kg;"));
    EXPECT_EQ(std::pair(Q::quantity_, std::string("1,2,kg;")), firstLexeme("1,2,kg;"));     // back to "1,2"
    EXPECT_EQ(std::pair(Q::unknown_, std::string("1,2,")), firstLexeme("1,2,"));
    EXPECT_EQ(std::pair(Q::unknown_, std::string("?")), firstLexeme("?"));
    EXPECT_EQ(std::pair(Q::eof_, std::string()), firstLexeme(""));
}

// testgen/stateLexers.cpp: the failure action of the main context counts its failures.
TEST(MainRollbackTest, FailureActionRunsOnlyWithoutAnyMatch) {
    using Failure = MainRollbackFailureLexer<std::string>;
    using F = Failure::Lexeme;
    auto expectFirstLexeme = [](const std::string& text, F lexeme, const std::string& match, int failures) {
        Failure lexer(text);
        EXPECT_EQ(lexeme, lexer.lex()) << "text: " << text;
        EXPECT_EQ(match, lexer.getMatchString());
        EXPECT_EQ(failures, lexer.getFailures()) << "text: " << text;
    };
    expectFirstLexeme("<!a>", F::tag_, "<!a>", 0);      // the late push succeeds
    expectFirstLexeme("1.!?", F::number_, "1", 0);      // it fails, back to the number
    expectFirstLexeme("<!?", F::unknown_, "<!?", 1);    // it fails, without accept
    expectFirstLexeme("<!", F::unknown_, "<!", 1);      // the same at the end of the input
}
