// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlPushedRollbackLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Rollback in a pushed context: when a longer match fails, the context goes back to the last complete match.
// In "(1.a)", the lexer reads "1." hoping for a range such as "1..5", finds "a", and goes back to the digit "1".
// The lexer is described in nl/NlPushedRollback.nl.

namespace
{
    using Lexer = NlPushedRollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    using Lexemes = std::vector<std::pair<L, std::string>>;

    const std::string arrow = "\xE2\x86\x92";   // U+2192, three bytes in UTF-8

    struct Result
    {
        Lexemes     lexemes;    // each lexeme with its text
        std::string matches;    // what the pushed context matched, as its actions see it: "digit(1) dot(.)"
    };

    Result lex(const std::string& text, Lexer::Options options = {})
    {
        Lexer lexer(text, options);
        Result result;
        for (auto lexeme = lexer.lex(); lexeme != L::eof_; lexeme = lexer.lex())
            result.lexemes.emplace_back(lexeme, lexer.getMatchString());
        result.matches = lexer.getMatches();
        return result;
    }

    // The whole text is one lexeme, in which the pushed context finds these matches.
    void expectOneLexeme(L lexeme, const std::string& text, const std::string& matches, Lexer::Options options = {})
    {
        auto result = lex(text, options);
        EXPECT_EQ((Lexemes{ {lexeme, text} }), result.lexemes);
        EXPECT_EQ(matches, result.matches);
    }
}

TEST(PushedRollbackTest, LongerMatchWinsWhenItSucceeds) {
    expectOneLexeme(L::group_, "(1..5)", "range(1..5)");
}

TEST(PushedRollbackTest, FailedLongerMatchGoesBackToTheShorterOne) {
    expectOneLexeme(L::group_, "(1.a)", "digit(1) dot(.) letter(a)");
    expectOneLexeme(L::group_, "(1..a)", "digit(1) dot(.) dot(.) letter(a)");
}

// The input ends where the range could go on: "1" is a digit, then "." ends the sentence.
TEST(PushedRollbackTest, EndOfInputEndsTheLongerMatch) {
    expectOneLexeme(L::sentence_, "&1.", "digit(1) full_stop(.)");
}

// "1." is an item number when it ends a line. The end of the input ends the line: no need to go back to the digit "1".
TEST(PushedRollbackTest, LineEndAnchorWinsOverTheShorterMatchAtTheEndOfTheInput) {
    auto result = lex("(1.");
    EXPECT_EQ((Lexemes{ {L::unknown_, "(1."} }), result.lexemes);   // nothing closes the group
    EXPECT_EQ("last_item(1.)", result.matches);
}

// The second "$" is not followed by a digit: no match, and nothing to go back to. The "-" read at the beginning of the
// first price, "-$5", does not count: that match is over.
TEST(PushedRollbackTest, NeverGoesBackToAnEarlierMatch) {
    auto result = lex("(-$5$?");
    EXPECT_EQ((Lexemes{ {L::unknown_, "(-$5$?"} }), result.lexemes);
    EXPECT_EQ("price(-$5)", result.matches);
}

// "<!" looks like the beginning of "<!--". Back to "<", whose pushed context Tag reads "!a>".
TEST(PushedRollbackTest, GoesBackToAPushingRule) {
    expectOneLexeme(L::group_, "(<!a>)", "tag(<!a>)");
}

// "]]" looks like the beginning of "]]>". Back to "]", which pops.
TEST(PushedRollbackTest, GoesBackToAPopRule) {
    EXPECT_EQ((Lexemes{ {L::bounds_, "[a]"}, {L::punctuation_, "]"}, {L::punctuation_, "."} }), lex("[a]].").lexemes);
}

// "x'" starts a hexadecimal string, but "z" is not a hexadecimal digit. In a pushed context, the failure of the push is
// final: the letter "x", then the quote, are not tried.
TEST(PushedRollbackTest, FailedPushIsFinalInAPushedContext) {
    expectOneLexeme(L::group_, "(x'4f')", "hex(x'4f')");
    auto result = lex("(x'zz)");
    EXPECT_EQ((Lexemes{ {L::unknown_, "(x'z"}, {L::letter_, "z"}, {L::punctuation_, ")"} }), result.lexemes);
    EXPECT_EQ("", result.matches);
}

// Back from "<!" to "<", which pushes Tag. Tag cannot read "1": the push fails, and the group with it.
TEST(PushedRollbackTest, FailedPushIsFinalAfterARollbackToo) {
    auto result = lex("(<!1");
    EXPECT_EQ((Lexemes{ {L::unknown_, "(<!1"} }), result.lexemes);
    EXPECT_EQ("", result.matches);
}

TEST(PushedRollbackTest, FailedPushGoesBackToAShorterLexemeInTheMainContext) {
    EXPECT_EQ((Lexemes{ {L::letter_, "x"}, {L::quote_, "'"}, {L::letter_, "z"}, {L::letter_, "z"} }), lex("x'zz").lexemes);
}

// "1.." is the bound "1" followed by "..", and also the beginning of the open range "1...!".
TEST(PushedRollbackTest, GoesBackToTheEndOfRWhenSHasAFixedLength) {
    expectOneLexeme(L::bounds_, "[1...!]", "open_range(1...!)");
    expectOneLexeme(L::bounds_, "[1...a]", "bound(1) dot(.) dot(.) dot(.) letter(a)");
}

// "@bob" is the "@" followed by a name, and also the beginning of the qualified name "@bob:c".
TEST(PushedRollbackTest, GoesBackToTheEndOfRWhenOnlyRHasAFixedLength) {
    expectOneLexeme(L::bounds_, "[@bob:c]", "qualified(@bob:c)");
    expectOneLexeme(L::bounds_, "[@bob:]", "at(@) letter(b) letter(o) letter(b) colon(:)");
}

// "--" at the beginning of a line looks like the separator "---". The second "-" is no longer at the beginning of a line.
TEST(PushedRollbackTest, ContextWithALineStartRule) {
    expectOneLexeme(L::notes_, "{\n---}", "line_end(\n) separator(---)");
    expectOneLexeme(L::notes_, "{\n--a}", "line_end(\n) bullet(-) dash(-) letter(a)");
}

// The failure action runs only when there is no complete match to go back to: here, at the "?".
TEST(PushedRollbackTest, FailureActionRunsOnlyWithoutACompleteMatch) {
    auto result = lex("{\n--?");
    EXPECT_EQ((Lexemes{ {L::unknown_, "{\n--?"} }), result.lexemes);
    EXPECT_EQ("line_end(\n) bullet(-) dash(-) failure(?)", result.matches);
}

// The "," after "2" announces another digit, which does not come: it is not part of the list.
// (After a ",", the automaton is back in its initial state: the lexer must not take it for the beginning of a match.)
TEST(PushedRollbackTest, ListGivesBackATrailingComma) {
    EXPECT_EQ((Lexemes{ {L::list_, "#1,2"}, {L::punctuation_, ","}, {L::letter_, "a"} }), lex("#1,2,a").lexemes);
    EXPECT_EQ((Lexemes{ {L::list_, "#1,2"}, {L::punctuation_, ","} }), lex("#1,2,").lexemes);
    // the initial state at the beginning of the match: nothing to go back to
    EXPECT_EQ((Lexemes{ {L::unknown_, "#a"} }), lex("#a").lexemes);
}

// The characters given back may cover several positions.
TEST(PushedRollbackTest, GivesBackAWholeUtf8Sequence) {
    expectOneLexeme(L::group_, "(1" + arrow + "2)", "mapping(1" + arrow + "2)");
    expectOneLexeme(L::group_, "(1" + arrow + "a)", "digit(1) arrow(" + arrow + ") letter(a)");
}

TEST(PushedRollbackTest, GivesBackAWholeCrlf) {
    const Lexer::Options crlf{ .lineEnds = Lexer::LineEnds::CrLf };
    expectOneLexeme(L::group_, "(1\r\n2)", "two_lines(1\r\n2)", crlf);
    expectOneLexeme(L::group_, "(1\r\na)", "digit(1) line_end(\r\n) letter(a)", crlf);
}

// Without rollback: a match that could go on ("1" may start a range) is complete at the end of the input. Its action
// runs, then the context fails because nothing closes the group.
TEST(PushedRollbackTest, PlainRuleCompleteAtTheEndOfTheInput) {
    auto result = lex("(1");
    EXPECT_EQ((Lexemes{ {L::unknown_, "(1"} }), result.lexemes);
    EXPECT_EQ("digit(1)", result.matches);
}
