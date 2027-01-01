// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include <NlLargeSetLexer.h>
#include <NlLargeSetContextsLexer.h>
#include <NlSmallSetLexer.h>
#include "../NanoLexer/LexerBuilder.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

using NanoLexer::NlLargeSetLexer;
using NanoLexer::NlLargeSetContextsLexer;
using NanoLexer::NlSmallSetLexer;

// A set of more intervals than RegularExpression::largeSetThreshold is a large set: a table of its intervals, emitted
// once in the generated lexer and tested by a binary search (ADR 0006). NlLargeSet.nl and NlLargeSetContexts.nl use the
// set L of 10 intervals below; NlSmallSet.nl a set of exactly 8 intervals and a set of single characters.

namespace
{
    using Tokens = std::vector<std::pair<std::string, std::u32string>>;     // lexeme name, match

    // the intervals of L, in NlLargeSet.nl and NlLargeSetContexts.nl
    const std::vector<std::pair<char32_t, char32_t>> intervalsOfL = {
        { 0x41, 0x5A }, { 0x61, 0x7A }, { 0xC0, 0xD6 }, { 0xD8, 0xF6 }, { 0x391, 0x3A1 },
        { 0x3A3, 0x3A9 }, { 0x410, 0x44F }, { 0x4E00, 0x9FFF }, { 0xAC00, 0xD7A3 }, { 0x1F600, 0x1F64F }
    };

    // The text in the encoding the lexer decodes for its code unit: UTF-8, UTF-16 or UTF-32.
    template <typename String>
    String encode(const std::u32string& text)
    {
        using CharT = typename String::value_type;
        String encoded;
        for (char32_t c : text)
        {
            if constexpr (sizeof(CharT) == 1)
            {
                if (c < 0x80)
                    encoded.push_back((CharT)c);
                else if (c < 0x800)
                {
                    encoded.push_back((CharT)(0xC0 | (c >> 6)));
                    encoded.push_back((CharT)(0x80 | (c & 0x3F)));
                }
                else if (c < 0x10000)
                {
                    encoded.push_back((CharT)(0xE0 | (c >> 12)));
                    encoded.push_back((CharT)(0x80 | ((c >> 6) & 0x3F)));
                    encoded.push_back((CharT)(0x80 | (c & 0x3F)));
                }
                else
                {
                    encoded.push_back((CharT)(0xF0 | (c >> 18)));
                    encoded.push_back((CharT)(0x80 | ((c >> 12) & 0x3F)));
                    encoded.push_back((CharT)(0x80 | ((c >> 6) & 0x3F)));
                    encoded.push_back((CharT)(0x80 | (c & 0x3F)));
                }
            }
            else if constexpr (sizeof(CharT) == 2)
            {
                if (c < 0x10000)
                    encoded.push_back((CharT)c);
                else
                {
                    encoded.push_back((CharT)(0xD800 + ((c - 0x10000) >> 10)));
                    encoded.push_back((CharT)(0xDC00 + ((c - 0x10000) & 0x3FF)));
                }
            }
            else
                encoded.push_back((CharT)c);
        }
        return encoded;
    }

    // Lexes the text, encoded for the lexer's code unit, and compares the lexemes and their matches to 'expected'.
    template <typename Lexer>
    void checkIn(const std::u32string& text, const Tokens& expected)
    {
        SCOPED_TRACE(typeid(typename Lexer::CharT).name());
        using String = std::basic_string<typename Lexer::CharT>;
        String input = encode<String>(text);
        Lexer lexer(input);
        size_t count = 0;
        for (auto l = lexer.lex(); l != Lexer::Lexeme::eof_; l = lexer.lex(), count++)
        {
            ASSERT_LT(count, expected.size()) << "more lexemes than expected";
            EXPECT_EQ(expected[count].first, lexer.getLexemeName(l)) << "lexeme " << count;
            EXPECT_TRUE(encode<String>(expected[count].second) == String(lexer.getMatchString())) << "match of lexeme " << count;
        }
        ASSERT_EQ(expected.size(), count) << "fewer lexemes than expected";
    }

    // in every code unit the generated lexer supports: the tables compile whatever CharT
    template <template <NanoLexer::BasicString> class Lexer>
    void checkInEveryCodeUnit(const std::u32string& text, const Tokens& expected)
    {
        checkIn<Lexer<std::string>>(text, expected);
        checkIn<Lexer<std::u16string>>(text, expected);
        checkIn<Lexer<std::u32string>>(text, expected);
        checkIn<Lexer<std::wstring>>(text, expected);
    }

    std::string readGenerated(const std::string& header)
    {
        std::ifstream stream(std::filesystem::path(GEN_DIR) / header, std::ios::binary);
        std::ostringstream text;
        text << stream.rdbuf();
        return text.str();
    }

    size_t countOf(const std::string& text, const std::string& part)
    {
        size_t count = 0;
        for (auto pos = text.find(part); pos != std::string::npos; pos = text.find(part, pos + part.size()))
            count++;
        return count;
    }

    // the method of a context in a generated header, up to the next method
    std::string methodOf(const std::string& header, const std::string& name)
    {
        auto start = header.find("bool " + name + "(){");
        if (start == std::string::npos)
            return "";
        auto end = header.find("\n        bool _nl_", start + 1);
        return header.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }
}

TEST(LargeSetTest, DescriptionsUseSetsAroundTheThreshold) {
    ASSERT_EQ(8u, RegularExpression::largeSetThreshold);   // NlSmallSet.nl has a set of exactly 8 intervals
    ASSERT_GT(intervalsOfL.size(), RegularExpression::largeSetThreshold);
}

// The first and last code point of each interval are in L, the code points just outside are in its complement, up to
// the supplementary plane.
TEST(LargeSetTest, IntervalBoundsAreInTheSet) {
    for (const auto& [first, last] : intervalsOfL)
    {
        SCOPED_TRACE(std::to_string(first));
        std::u32string before(1, first - 1), word{ first, last }, after(1, last + 1);
        checkInEveryCodeUnit<NlLargeSetLexer>(before + word + after, { {"other", before}, {"word", word}, {"other", after} });
    }
}

TEST(LargeSetTest, WordsAcrossIntervals) {
    std::u32string word = U"Az\u00C0\u00F6\u0391\u03A9\u0410\u4E2D\uAC00\U0001F600\U0001F64F";
    checkInEveryCodeUnit<NlLargeSetLexer>(word + U" " + word, { {"word", word}, {"other", U" "}, {"word", word} });
}

// The complement [^...] matches every code point out of the intervals, from 0 to 0x10FFFF, and not the end of the
// input: after a match of the complement, the lexer returns eof.
TEST(LargeSetTest, ComplementMatchesTheRest) {
    std::u32string rest = U"@[`{\u00D7\u00F7\u03A2\u0450\uD7A4\U0001F5FF\U0001F650\U0010FFFF";
    rest.insert(rest.begin(), U'\0');
    checkInEveryCodeUnit<NlLargeSetLexer>(rest, { {"other", rest} });
    checkInEveryCodeUnit<NlLargeSetLexer>(U"ab12", { {"word", U"ab"}, {"other", U"12"} });
    checkInEveryCodeUnit<NlLargeSetLexer>(U"12\u4E2D", { {"other", U"12"}, {"word", U"\u4E2D"} });
}

// The set and its complement are tested in three states through a single table.
TEST(LargeSetTest, SetAndComplementShareOneTable) {
    auto header = readGenerated("NlLargeSetLexer.h");
    ASSERT_FALSE(header.empty());
    EXPECT_EQ(1u, countOf(header, "static constexpr _nl_Interval _nl_set"));
    EXPECT_EQ(1u, countOf(header, "static constexpr _nl_Interval _nl_set0[]"));
    EXPECT_EQ(1u, countOf(header, "if (!_nl_inSet(_nl_set0, _nl_c))"));
    EXPECT_EQ(2u, countOf(header, "if (_nl_inSet(_nl_set0, _nl_c))"));
    EXPECT_EQ(0u, countOf(header, "_nl_c>="));      // no inline condition
}

// The main context and a pushed context share the table of L.
TEST(LargeSetTest, ContextsShareOneTable) {
    auto header = readGenerated("NlLargeSetContextsLexer.h");
    ASSERT_FALSE(header.empty());
    EXPECT_EQ(1u, countOf(header, "static constexpr _nl_Interval _nl_set"));
    EXPECT_NE(0u, countOf(methodOf(header, "_nl_main"), "_nl_inSet(_nl_set0, _nl_c)"));
    EXPECT_NE(0u, countOf(methodOf(header, "_nl_ctx_Inner"), "_nl_inSet(_nl_set0, _nl_c)"));
    checkInEveryCodeUnit<NlLargeSetContextsLexer>(U"x(\u00C0b\U0001F600)\u4E2D",
        { {"word", U"x"}, {"group", U"(\u00C0b\U0001F600)"}, {"word", U"\u4E2D"} });
    checkInEveryCodeUnit<NlLargeSetContextsLexer>(U"(a1)", { {"unknown", U"(a1"}, {"unknown", U")"} });
}

// A set of at most largeSetThreshold intervals stays an inline condition, and single characters switch cases: no table.
TEST(LargeSetTest, SmallSetsStayInline) {
    auto header = readGenerated("NlSmallSetLexer.h");
    ASSERT_FALSE(header.empty());
    EXPECT_EQ(0u, countOf(header, "_nl_inSet"));
    EXPECT_EQ(0u, countOf(header, "_nl_Interval"));
    EXPECT_EQ(1u, countOf(header, "case 945: case 947: case 949:"));
    EXPECT_EQ(2u, countOf(header, "if ((_nl_c>='A'&&_nl_c<='B')||(_nl_c>='D'&&_nl_c<='E')||(_nl_c>='G'&&_nl_c<='H')||(_nl_c>='J'&&_nl_c<='K')"
                                  "||(_nl_c>='M'&&_nl_c<='N')||(_nl_c>='P'&&_nl_c<='Q')||(_nl_c>='S'&&_nl_c<='T')||(_nl_c>='V'&&_nl_c<='W'))"));
    checkInEveryCodeUnit<NlSmallSetLexer>(U"ABW\u03B1VC\u03B5",
        { {"eight", U"ABW"}, {"greek", U"\u03B1"}, {"eight", U"V"}, {"unknown", U"C"}, {"greek", U"\u03B5"} });
}
