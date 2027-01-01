// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <RollbackLexer.h>
#include <SkipAttemptLexer.h>
#include <SkipOneCharLexer.h>
#include <sstream>
#include <type_traits>
#include "checkLexemes.h"

using namespace NanoLexer;

// The lexers of this file are defined in testgen/stateLexers.cpp: words, new lines and comments, the line count being in
// the lexer state; Rollback also has a rule '/'.

static_assert(BasicString<std::string>);
static_assert(BasicString<std::wstring>);
static_assert(BasicString<std::u32string>);
static_assert(!BasicString<std::istringstream>);
static_assert(!BasicString<std::string_view>);
static_assert(!BasicString<const char*>);
// several generated lexers are included in this translation unit
static_assert(std::is_same_v<std::string_view, decltype(std::declval<RollbackLexer<std::string>>().getMatchString())>);
static_assert(std::is_same_v<std::wstring_view, decltype(std::declval<RollbackLexer<std::wstring>>().getMatchString())>);

namespace
{
    // Lexes the whole text and returns each lexeme (as its enum value) with its match string.
    template <typename Lexer>
    std::vector<std::pair<int, std::string>> lexAll(Lexer& lexer)
    {
        std::vector<std::pair<int, std::string>> lexemes;
        for (int lex = (int)lexer.lex(); lex != (int)Lexer::Lexeme::eof_; lex = (int)lexer.lex())
            lexemes.emplace_back(lex, lexer.getMatchString());
        return lexemes;
    }
}

// The push of Comment fails at the end of the input: the lexer rolls back to the accepted '/', and the line counted by
// Comment before the failure is uncounted.
TEST(LexerStateTest, RollbackUndoesPushedContextEffects) {
    using Lexer = RollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    std::string text = "/* x\nab";
    Lexer lexer(text);
    ASSERT_EQ(L::slash_, lexer.lex());
    ASSERT_EQ("/", lexer.getMatchString());
    ASSERT_EQ(1, lexer.getLine());
    std::vector<std::pair<int, std::string>> expected = { {(int)L::unknown_, "*"}, {(int)L::unknown_, " "}, {(int)L::word_, "x"},
        {(int)L::new_line_, "\n"}, {(int)L::word_, "ab"} };
    ASSERT_EQ(expected, lexAll(lexer));
    ASSERT_EQ(2, lexer.getLine());
}

// SkipAttempt: each failed attempt is one unknown lexeme, made of what it read ("/e": the "e" that ends the attempt
// too); the next lexeme starts right after it.
TEST(LexerStateTest, SkipAttemptGivesOneUnknownLexemePerFailedAttempt) {
    using Lexer = SkipAttemptLexer<std::string>;
    using L = Lexer::Lexeme;
    std::vector<Token<L>> expectedLexemes = { {L::word_, "ab"}, {L::unknown_, "?"}, {L::unknown_, "!"}, {L::word_, "cd"},
        {L::unknown_, "/e"}, {L::unknown_, "/* x\ny"} };
    checkLexemes<Lexer, L>("ab?!cd/e/* x\ny", expectedLexemes);
}

// SkipAttempt: the effects of the actions run during a failed attempt are kept.
TEST(LexerStateTest, SkipAttemptKeepsEffectsOfFailedAttempt) {
    using Lexer = SkipAttemptLexer<std::string>;
    std::string text = "a/* x\ny";
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::word_, lexer.lex());
    ASSERT_EQ(Lexer::Lexeme::unknown_, lexer.lex());
    ASSERT_EQ("/* x\ny", lexer.getMatchString());
    ASSERT_EQ(6, lexer.getMatchLength());
    ASSERT_EQ(2, lexer.getLine());
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}

// SkipOneChar: unknown lexemes are one character long and lexing restarts at the next character.
TEST(LexerStateTest, SkipOneCharGivesOneCharUnknownLexemes) {
    using Lexer = SkipOneCharLexer<std::string>;
    using L = Lexer::Lexeme;
    std::vector<Token<L>> expectedLexemes = { {L::word_, "ab"}, {L::unknown_, "?"}, {L::unknown_, "!"}, {L::word_, "cd"},
        {L::unknown_, "/"}, {L::word_, "e"}, {L::unknown_, "/"}, {L::unknown_, "*"}, {L::unknown_, " "}, {L::word_, "x"},
        {L::new_line_, "\n"}, {L::word_, "y"} };
    checkLexemes<Lexer, L>("ab?!cd/e/* x\ny", expectedLexemes);
}

// SkipOneChar: the line counted by Comment during the failed attempt is uncounted.
TEST(LexerStateTest, SkipOneCharUndoesEffectsOfFailedAttempt) {
    using Lexer = SkipOneCharLexer<std::string>;
    std::string text = "a/* x\ny";
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::word_, lexer.lex());
    ASSERT_EQ(Lexer::Lexeme::unknown_, lexer.lex());
    ASSERT_EQ("/", lexer.getMatchString());
    ASSERT_EQ(1, lexer.getLine());
    while (lexer.lex() != Lexer::Lexeme::eof_)
        ;
    ASSERT_EQ(2, lexer.getLine());  // the new line, lexed again by the main context
}

// A lexer instantiated on std::wstring gives std::wstring_view matches.
TEST(LexerStateTest, WideStringLexerLexes) {
    using Lexer = RollbackLexer<std::wstring>;
    using L = Lexer::Lexeme;
    // a character beyond the range of char inside the comment, matched by a negated class, and in the main context
    const std::wstring han(1, (wchar_t)0x4e2d);
    std::wstring text = L"ab\n/* " + han + L"\n */" + han + L"/cd";
    Lexer lexer(text);
    std::vector<std::pair<L, std::wstring>> expected = { {L::word_, L"ab"}, {L::new_line_, L"\n"}, {L::comment_, L"/* " + han + L"\n */"},
        {L::unknown_, han}, {L::slash_, L"/"}, {L::word_, L"cd"}, {L::eof_, L""} };
    for (const auto& [lexeme, str] : expected)
    {
        ASSERT_EQ(lexeme, lexer.lex());
        std::wstring_view match = lexer.getMatchString();
        ASSERT_TRUE(str == match);
    }
    ASSERT_EQ(3, lexer.getLine());
}
