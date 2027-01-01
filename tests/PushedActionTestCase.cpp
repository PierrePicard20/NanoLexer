// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlPushedActionsLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// What the actions of a pushed context see. In each of them, getMatchString() goes from the beginning of the whole lexeme
// to the end of the match of the rule. The character after the match is never included, whatever it is.
// The lexer is described in nl/NlPushedActions.nl.

namespace
{
    // The actions run, in order: the name of the rule and the match string its action sees.
    template <typename String>
    using Actions = std::vector<std::pair<std::string, String>>;

    // Checks that the whole text is one lexeme, or unknown text, during which these actions run.
    template <typename String>
    void expectActions(const String& text, const Actions<String>& expected, bool crlf = false, bool unknown = false)
    {
        using Lexer = NlPushedActionsLexer<String>;
        Lexer lexer(text, { .lineEnds = crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None });
        EXPECT_EQ(unknown, lexer.lex() == Lexer::Lexeme::unknown_);
        EXPECT_TRUE(text == lexer.getMatchString());

        Actions<String> actions;
        for (const auto& seen : lexer.getSeen())
        {
            actions.emplace_back(seen.rule, seen.matchString);
            EXPECT_EQ((int)seen.matchString.size(), seen.matchLength) << "in the action of " << seen.rule;
        }
        EXPECT_EQ(expected, actions);
    }

    void expectActions(const std::string& text, const Actions<std::string>& expected)
    {
        expectActions<std::string>(text, expected);
    }

    // With the line end CrLf: "\r\n" is read as one character.
    void expectActionsWithCrLf(const std::string& text, const Actions<std::string>& expected)
    {
        expectActions<std::string>(text, expected, true);
    }

    // The input ends before the pushed context does: the text is unknown, but the actions have run.
    void expectActionsBeforeTheEndOfTheInput(const std::string& text, const Actions<std::string>& expected)
    {
        expectActions<std::string>(text, expected, false, true);
    }
}

// The closing quote tells that the characters are complete: it is read, but the action does not see it.
TEST(PushedActionTest, DoesNotSeeTheCharacterThatEndsTheMatch) {
    expectActions(R"("ab")", { {"characters", R"("ab)"} });
}

// Nothing can follow "\n" in the rules: the match ends without reading further.
TEST(PushedActionTest, SeesAMatchThatCannotGoOn) {
    expectActions(R"("\n")", { {"escape", R"("\n)"} });
}

TEST(PushedActionTest, SeesTheLexemeFromItsBeginning) {
    expectActions(R"("ab\n")", {
        {"characters", R"("ab)"},
        {"escape",     R"("ab\n)"} });
}

TEST(PushedActionTest, SeesAMatchEndedByTheEndOfTheInput) {
    expectActionsBeforeTheEndOfTheInput(R"("ab)", { {"characters", R"("ab)"} });
}

// "\x" is an escape, and the beginning of the longer "\x4".
TEST(PushedActionTest, SeesTheWholeLongerMatch) {
    expectActions(R"("\x4")", { {"hex_escape", R"("\x4)"} });
}

// "\x" could go on as "\x4". The "z" ends it, and is read again by the next match.
TEST(PushedActionTest, DoesNotSeeTheCharacterThatRefusesALongerMatch) {
    expectActions(R"("\xz")", {
        {"escape",     R"("\x)"},
        {"characters", R"("\xz)"} });
}

// ---- The character after the match covers several positions: the action sees none of them

TEST(PushedActionTest, DoesNotSeeAUtf8SequenceAfterTheMatch) {
    const std::string euro = "\xE2\x82\xAC";    // U+20AC, three bytes
    expectActions(R"("\x)" + euro + R"(")", {
        {"escape",     R"("\x)"},
        {"characters", R"("\x)" + euro} });
}

TEST(PushedActionTest, DoesNotSeeASurrogatePairAfterTheMatch) {
    const std::u16string emoji = u"\U0001F600"; // two UTF-16 code units
    expectActions<std::u16string>(uR"("\x)" + emoji + uR"(")", {
        {"escape",     uR"("\x)"},
        {"characters", uR"("\x)" + emoji} });
}

TEST(PushedActionTest, DoesNotSeeACrlfAfterTheMatch) {
    const std::string crlf = "\r\n";
    expectActionsWithCrLf(R"("\x)" + crlf + R"(")", {
        {"escape",     R"("\x)"},
        {"characters", R"("\x)" + crlf} });
}

// ---- Context with a rule anchored at the beginning of a line

TEST(PushedActionTest, DoesNotSeeTheLineEndAfterAWord) {
    expectActions("{ab\n-c}", {
        {"word",     "{ab"},
        {"line_end", "{ab\n"},
        {"bullet",   "{ab\n-"},
        {"word",     "{ab\n-c"} });
}

TEST(PushedActionTest, DoesNotSeeTheCrlfAfterAWord) {
    expectActionsWithCrLf("{ab\r\n-c}", {
        {"word",     "{ab"},
        {"line_end", "{ab\r\n"},
        {"bullet",   "{ab\r\n-"},
        {"word",     "{ab\r\n-c"} });
}

// ---- Context with a rollback

// The "a" ends the number at once: there is no rollback.
TEST(PushedActionTest, DoesNotSeeTheLetterAfterANumber) {
    expectActions("(12a)", {
        {"number", "(12"},
        {"word",   "(12a"} });
}

// "12." may be the beginning of a range. The "a" refuses it: the lexer goes back to the number "12".
TEST(PushedActionTest, DoesNotSeeTheTextGivenBackByARollback) {
    expectActions("(12.a)", {
        {"number", "(12"},
        {"dot",    "(12."},
        {"word",   "(12.a"} });
}

TEST(PushedActionTest, DoesNotSeeTheUtf8SequenceAfterANumber) {
    const std::string arrow = "\xE2\x86\x92";   // U+2192, three bytes
    expectActions("(12" + arrow + "a)", {
        {"number", "(12"},
        {"arrow",  "(12" + arrow},
        {"word",   "(12" + arrow + "a"} });
}

TEST(PushedActionTest, SeesANumberEndedByTheEndOfTheInput) {
    expectActionsBeforeTheEndOfTheInput("(12", { {"number", "(12"} });
}
