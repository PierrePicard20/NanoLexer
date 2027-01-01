// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <gtest/gtest.h>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

// A lexeme and its locations as a test writes them: {L::word_, "ab", "1:1", "1:3"} is the word "ab", which begins at
// line 1, column 1 and ends just before line 1, column 3.
template <typename Lexer, typename String = std::string>
struct Located
{
    typename Lexer::Lexeme lexeme;
    String text;
    std::string begin;
    std::string end;
};

template <typename Location>
std::string toText(const Location& location)
{
    return std::to_string(location.line) + ":" + std::to_string(location.column);
}

// The text between quotes, printable whatever its characters: "a\n", "\xC3\xA9", "\x20AC".
template <typename StringView>
std::string quoted(const StringView& text)
{
    std::string result = "\"";
    for (auto c : text)
    {
        auto unit = (unsigned)c & (sizeof(c) == 1 ? 0xFFu : 0xFFFFFFFFu);
        char hexa[16];
        std::snprintf(hexa, sizeof(hexa), "\\x%02X", unit);
        result += c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : (unit >= ' ' && unit <= '~') ? std::string(1, (char)c) : hexa;
    }
    return result + "\"";
}

// Lexes to the end of the input and compares each lexeme, the end of the input (eof_) included, with 'expected'.
// 'isAsked' tells for which lexemes, by index, the locations are asked: all of them by default.
// A failure shows the lexeme with both locations: word "ab" from 1:1 to 1:3.
template <typename Lexer, typename String = std::string>
void checkLocations(Lexer& lexer, const std::vector<Located<Lexer, String>>& expected,
                    std::function<bool(std::size_t)> isAsked = [](std::size_t) { return true; })
{
    auto describe = [&](auto lexeme, const auto& text, const std::string& begin, const std::string& end)
        {
            return std::string(lexer.getLexemeName(lexeme)) + " " + quoted(text) + " from " + begin + " to " + end;
        };
    for (std::size_t i = 0; i < expected.size(); i++)
    {
        auto lexeme = lexer.lex();
        bool asked = isAsked(i);
        ASSERT_EQ(describe(expected[i].lexeme, expected[i].text, asked ? expected[i].begin : "?", asked ? expected[i].end : "?"),
                  describe(lexeme, lexer.getMatchString(), asked ? toText(lexer.getBeginLocation()) : "?", asked ? toText(lexer.getEndLocation()) : "?"));
    }
    ASSERT_TRUE(!expected.empty() && expected.back().lexeme == Lexer::Lexeme::eof_) << "the expected lexemes must end with eof_";
}
