// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <UnicodeLexer.h>
#include <NlDecodeLexer.h>
#include <NlDecodeTrailingLexer.h>
#include <NlDecodeSkipOneLexer.h>
#include <NlEofMemberLexer.h>
#include <iomanip>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Input decoding of the generated lexers: a 1-byte CharT is read as UTF-8, a 2-byte CharT as UTF-16, unless the option
// codeUnits is set. A character may cover several positions; the match string and length stay in positions.

namespace
{
    template <typename Lexer>
    using Lexemes = std::vector<std::pair<typename Lexer::Lexeme, int>>;

    // Lexes to the end of the input; returns each lexeme with its match length, in positions.
    template <typename Lexer, typename String>
    Lexemes<Lexer> lexAll(const String& text, typename Lexer::Options options = {})
    {
        Lexer lexer(text, options);
        Lexemes<Lexer> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer::Lexeme::eof_; lex = lexer.lex())
        {
            EXPECT_EQ((int)lexer.getMatchString().size(), lexer.getMatchLength());
            lexemes.emplace_back(lex, lexer.getMatchLength());
        }
        return lexemes;
    }

    std::u8string toU8(const std::string& bytes)
    {
        return std::u8string(bytes.begin(), bytes.end());
    }

    std::u16string units(std::initializer_list<unsigned> values)
    {
        std::u16string text;
        for (unsigned v : values)
            text += (char16_t)v;
        return text;
    }

    // Characters read forward (each with the match length after it) and the match lengths visited backward.
    struct Reading
    {
        std::vector<std::pair<int, int>> forward;
        std::vector<int> backward;
        bool operator==(const Reading&) const = default;
    };

    // Reads the whole input with get(), then gives it back with unget() (NlDecode, mode 0).
    template <typename String>
    Reading read(const String& text, typename NlDecodeLexer<String>::Options options = {})
    {
        NlDecodeLexer<String> lexer(text, options);
        lexer.lex();
        return { lexer.forward(), lexer.backward() };
    }

    // The match length after less(cut), once the whole input is read (NlDecode, mode 1).
    template <typename String>
    int lengthAfterLess(const String& text, unsigned int cut, typename NlDecodeLexer<String>::Options options = {})
    {
        NlDecodeLexer<String> lexer(text, options);
        lexer.lessAfterReading(cut);
        lexer.lex();
        return lexer.getMatchLength();
    }

    // The reading expected from a list of characters, each with the position where it ends.
    Reading expectedReading(const std::vector<std::pair<int, int>>& characters)
    {
        Reading reading{ characters, {} };
        for (size_t i = characters.size(); i-- > 0;)
            reading.backward.push_back(i == 0 ? 0 : characters[i - 1].second);
        return reading;
    }

    // Reference UTF-8 decoder, from the well-formed byte sequences of the Unicode Standard (Table 3-7). A byte that does
    // not start a well-formed sequence is one character U+DC00 + byte.
    std::vector<std::pair<int, int>> referenceUtf8(const std::string& text)
    {
        struct Row { int length; unsigned char lo[4]; unsigned char hi[4]; };
        static const Row rows[] = {
            { 1, { 0x00 }, { 0x7F } },
            { 2, { 0xC2, 0x80 }, { 0xDF, 0xBF } },
            { 3, { 0xE0, 0xA0, 0x80 }, { 0xE0, 0xBF, 0xBF } },
            { 3, { 0xE1, 0x80, 0x80 }, { 0xEC, 0xBF, 0xBF } },
            { 3, { 0xED, 0x80, 0x80 }, { 0xED, 0x9F, 0xBF } },
            { 3, { 0xEE, 0x80, 0x80 }, { 0xEF, 0xBF, 0xBF } },
            { 4, { 0xF0, 0x90, 0x80, 0x80 }, { 0xF0, 0xBF, 0xBF, 0xBF } },
            { 4, { 0xF1, 0x80, 0x80, 0x80 }, { 0xF3, 0xBF, 0xBF, 0xBF } },
            { 4, { 0xF4, 0x80, 0x80, 0x80 }, { 0xF4, 0x8F, 0xBF, 0xBF } },
        };
        static const unsigned leadMask[] = { 0, 0x7F, 0x1F, 0x0F, 0x07 };
        std::vector<std::pair<int, int>> characters;
        size_t pos = 0;
        while (pos < text.size())
        {
            int length = 0;
            for (const Row& row : rows)
            {
                bool match = pos + row.length <= text.size();
                for (int k = 0; match && k < row.length; k++)
                {
                    unsigned char b = (unsigned char)text[pos + k];
                    match = b >= row.lo[k] && b <= row.hi[k];
                }
                if (match)
                {
                    length = row.length;
                    break;
                }
            }
            int cp;
            if (length == 0)
            {
                cp = 0xDC00 + (unsigned char)text[pos];
                length = 1;
            }
            else
            {
                cp = (unsigned char)text[pos] & leadMask[length];
                for (int k = 1; k < length; k++)
                    cp = (cp << 6) | ((unsigned char)text[pos + k] & 0x3F);
            }
            pos += length;
            characters.emplace_back(cp, (int)pos);
        }
        return characters;
    }

    // Reference UTF-16 decoder: a high surrogate followed by a low one is a pair, any other unit is its own value.
    template <typename String>
    std::vector<std::pair<int, int>> referenceUtf16(const String& text)
    {
        std::vector<std::pair<int, int>> characters;
        size_t pos = 0;
        while (pos < text.size())
        {
            unsigned u = (unsigned)text[pos];
            unsigned next = pos + 1 < text.size() ? (unsigned)text[pos + 1] : 0;
            if (u >= 0xD800 && u <= 0xDBFF && next >= 0xDC00 && next <= 0xDFFF)
            {
                pos += 2;
                characters.emplace_back(0x10000 + ((u - 0xD800) << 10) + (next - 0xDC00), (int)pos);
            }
            else
                characters.emplace_back(u, (int)++pos);
        }
        return characters;
    }

    template <typename String>
    std::string hex(const String& text)
    {
        std::ostringstream out;
        for (auto c : text)
            out << std::hex << std::setw(sizeof(c) * 2) << std::setfill('0') << (unsigned)(std::make_unsigned_t<decltype(c)>)c << ' ';
        return out.str();
    }
}

// é, 中 and U+1F600 are single characters in a UTF-8 std::string, of 2, 3 and 4 positions.
TEST(InputDecodingTest, Utf8MatchesCodePoints) {
    using Lexer = UnicodeLexer<std::string>;
    using L = Lexer::Lexeme;
    std::string text = "\xC3\xA9 \xE4\xB8\xAD \xF0\x9F\x98\x80";
    Lexemes<Lexer> expected = { {L::eacute_, 2}, {L::space_, 1}, {L::zhong_, 3}, {L::space_, 1}, {L::grinning_, 4} };
    ASSERT_EQ(expected, lexAll<Lexer>(text));
}

// std::u8string is read as std::string.
TEST(InputDecodingTest, U8StringIsUtf8) {
    using Lexer = UnicodeLexer<std::u8string>;
    using L = Lexer::Lexeme;
    std::u8string text = toU8("\xC3\xA9 \xE4\xB8\xAD \xF0\x9F\x98\x80\xFF");
    Lexemes<Lexer> expected = { {L::eacute_, 2}, {L::space_, 1}, {L::zhong_, 3}, {L::space_, 1}, {L::grinning_, 4}, {L::escaped_, 1} };
    ASSERT_EQ(expected, lexAll<Lexer>(text));
}

// é and 中 are one position in UTF-16, U+1F600 is a surrogate pair of two positions.
TEST(InputDecodingTest, Utf16MatchesCodePoints) {
    using Lexer = UnicodeLexer<std::u16string>;
    using L = Lexer::Lexeme;
    std::u16string text = u"\u00E9 \u4E2D \U0001F600";
    Lexemes<Lexer> expected = { {L::eacute_, 1}, {L::space_, 1}, {L::zhong_, 1}, {L::space_, 1}, {L::grinning_, 2} };
    ASSERT_EQ(expected, lexAll<Lexer>(text));
}

// std::wstring is UTF-16 where wchar_t is 16 bits (Windows), not decoded where it is 32 bits.
TEST(InputDecodingTest, WStringFollowsTheSizeOfWchar) {
    using Lexer = UnicodeLexer<std::wstring>;
    using L = Lexer::Lexeme;
    std::wstring text = L"\u4E2D\U0001F600";
    Lexemes<Lexer> expected = { {L::zhong_, 1}, {L::grinning_, sizeof(wchar_t) == 2 ? 2 : 1} };
    ASSERT_EQ(expected, lexAll<Lexer>(text));
}

// With the option codeUnits, every code unit is one character: a std::string holding Latin-1 is read byte by byte.
TEST(InputDecodingTest, CodeUnitsOption) {
    using Lexer = UnicodeLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::other_, 1}, {L::other_, 1} }), lexAll<Lexer>(std::string("\xC3\xA9"), { .codeUnits = true }));
    ASSERT_EQ((Lexemes<Lexer>{ {L::eacute_, 1} }), lexAll<Lexer>(std::string("\xE9"), { .codeUnits = true }));     // é in Latin-1
    ASSERT_EQ((Lexemes<Lexer>{ {L::escaped_, 1} }), lexAll<Lexer>(std::string("\xE9")));                          // invalid UTF-8

    using Lexer16 = UnicodeLexer<std::u16string>;
    using L16 = Lexer16::Lexeme;
    ASSERT_EQ((Lexemes<Lexer16>{ {L16::surrogate_, 1}, {L16::surrogate_, 1} }), lexAll<Lexer16>(std::u16string(u"\U0001F600"), { .codeUnits = true }));

    ASSERT_EQ((Reading{ { {0xC3, 1}, {0xA9, 2} }, { 1, 0 } }), read(std::string("\xC3\xA9"), { .codeUnits = true }));
}

// Each byte that does not belong to a valid UTF-8 sequence is one character U+DC00 + byte.
TEST(InputDecodingTest, InvalidUtf8) {
    using Lexer = UnicodeLexer<std::string>;
    using L = Lexer::Lexeme;
    auto escaped = [](int count) { return Lexemes<Lexer>(count, { L::escaped_, 1 }); };
    ASSERT_EQ(escaped(2), lexAll<Lexer>(std::string("\xE4\xB8")));          // truncated
    ASSERT_EQ(escaped(2), lexAll<Lexer>(std::string("\xC0\xAF")));          // overlong '/'
    ASSERT_EQ(escaped(3), lexAll<Lexer>(std::string("\xE0\x80\xAF")));      // overlong '/'
    ASSERT_EQ(escaped(3), lexAll<Lexer>(std::string("\xED\xA0\x80")));      // encoded surrogate U+D800
    ASSERT_EQ(escaped(4), lexAll<Lexer>(std::string("\xF4\x90\x80\x80")));  // U+110000
    ASSERT_EQ(escaped(1), lexAll<Lexer>(std::string("\x80")));              // stray continuation byte
    ASSERT_EQ((Lexemes<Lexer>{ {L::other_, 2}, {L::escaped_, 1} }), lexAll<Lexer>(std::string("\xC3\x80\x80")));   // À, then a stray byte
    ASSERT_EQ((Lexemes<Lexer>{ {L::escaped_, 1}, {L::word_, 1} }), lexAll<Lexer>(std::string("\xE4" "a")));
    // the values, and '.' matching them
    ASSERT_EQ((Reading{ { {0xDCE4, 1}, {0xDCB8, 2}, {'A', 3} }, { 2, 1, 0 } }), read(std::string("\xE4\xB8" "A")));
}

// A lone surrogate is one character, its own value.
TEST(InputDecodingTest, LoneSurrogates) {
    using Lexer = UnicodeLexer<std::u16string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::surrogate_, 1} }), lexAll<Lexer>(units({ 0xD800 })));
    ASSERT_EQ((Lexemes<Lexer>{ {L::surrogate_, 1} }), lexAll<Lexer>(units({ 0xDFFF })));
    ASSERT_EQ((Lexemes<Lexer>{ {L::surrogate_, 1}, {L::surrogate_, 1} }), lexAll<Lexer>(units({ 0xDC00, 0xD800 })));
    ASSERT_EQ((Lexemes<Lexer>{ {L::surrogate_, 1}, {L::word_, 1} }), lexAll<Lexer>(units({ 0xDBFF, 'a' })));
    ASSERT_EQ((Reading{ { {0xD800, 1}, {0xD800, 2}, {0x10000, 4} }, { 2, 1, 0 } }), read(units({ 0xD800, 0xD800, 0xD800, 0xDC00 })));
}

// The end of the input is eof (-1), distinct from U+FFFF, which Traits::eof() is for a 16-bit CharT.
TEST(InputDecodingTest, UFFFFIsNotTheEnd) {
    ASSERT_EQ((Reading{ { {0xFFFF, 1}, {'a', 2} }, { 1, 0 } }), read(units({ 0xFFFF, 'a' })));
    using Lexer = UnicodeLexer<std::u16string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::other_, 1}, {L::word_, 1} }), lexAll<Lexer>(units({ 0xFFFF, 'a' })));
}

// A %state member named eof hides the public constant in the actions only: the generated code still finds the end of the
// input, and a NUL character is not taken for it.
TEST(InputDecodingTest, EofMemberDoesNotHideTheEnd) {
    using Lexer = NlEofMemberLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, 1}, {L::nul_, 1}, {L::word_, 2} }), lexAll<Lexer>(std::string("a\0bc", 4)));
}

// unget() gives back exactly one character, whatever its number of positions.
TEST(InputDecodingTest, UngetGivesBackOneCharacter) {
    ASSERT_EQ((Reading{ { {'a', 1}, {0x4E2D, 4}, {0x1F600, 8} }, { 4, 1, 0 } }), read(std::string("a\xE4\xB8\xAD\xF0\x9F\x98\x80")));
    ASSERT_EQ((Reading{ { {0xC0, 2}, {0xDC80, 3} }, { 2, 0 } }), read(std::string("\xC3\x80\x80")));
    ASSERT_EQ((Reading{ { {'a', 1}, {0x1F600, 3} }, { 1, 0 } }), read(std::u16string(u"a\U0001F600")));
}

// less(n) moves a cut inside a character to the start of that character.
TEST(InputDecodingTest, LessMovesACutToTheCharacterStart) {
    std::string text = "a\xE4\xB8\xAD\xF0\x9F\x98\x80";     // a: 0, 中: 1-3, U+1F600: 4-7
    ASSERT_EQ(1, lengthAfterLess(text, 1));
    ASSERT_EQ(1, lengthAfterLess(text, 2));
    ASSERT_EQ(1, lengthAfterLess(text, 3));
    ASSERT_EQ(4, lengthAfterLess(text, 4));
    ASSERT_EQ(4, lengthAfterLess(text, 5));
    ASSERT_EQ(4, lengthAfterLess(text, 7));
    ASSERT_EQ(8, lengthAfterLess(text, 8));
    // a stray continuation byte after a valid sequence is a character of its own
    ASSERT_EQ(1, lengthAfterLess(std::string("a\xC3\x80\x80"), 2));
    ASSERT_EQ(3, lengthAfterLess(std::string("a\xC3\x80\x80"), 3));
    std::u16string text16 = u"a\U0001F600b";
    ASSERT_EQ(1, lengthAfterLess(text16, 2));
    ASSERT_EQ(3, lengthAfterLess(text16, 3));
}

// The line end CrLf composes with decoding: "\r\n" is one '\n' of two positions.
TEST(InputDecodingTest, CrLfLineEndWithDecoding) {
    ASSERT_EQ((Reading{ { {0xE9, 2}, {'\n', 4}, {0x4E2D, 7} }, { 4, 2, 0 } }), read(std::string("\xC3\xA9\r\n\xE4\xB8\xAD"), { .lineEnds = NlDecodeLexer<std::string>::LineEnds::CrLf }));
    ASSERT_EQ((Reading{ { {0xE9, 1}, {'\n', 3}, {0x1F600, 5} }, { 3, 1, 0 } }), read(std::u16string(u"\u00E9\r\n\U0001F600"), { .lineEnds = NlDecodeLexer<std::u16string>::LineEnds::CrLf }));
}

// get() reads each line end of the option lineEnds as one '\n', and unget() gives back all its positions.
TEST(InputDecodingTest, LineEndsAreReadWhole) {
    using E8 = NlDecodeLexer<std::string>::LineEnds;
    ASSERT_EQ(expectedReading({ {'a', 1}, {'\n', 2}, {'b', 3}, {'\n', 5}, {'c', 6}, {'\n', 9}, {'\n', 10}, {'\n', 12} }),
              read(std::string("a\rb\xC2\x85" "c\xE2\x80\xA8\v\r\n"), { .lineEnds = E8::Uts18 }));
    ASSERT_EQ(expectedReading({ {'\n', 3}, {'\n', 4} }), read(std::string("\xE2\x80\xA9\f"), { .lineEnds = E8::LsPs | E8::VtFf }));
    // Cr without CrLf: the '\r' of "\r\n" is ordinary
    ASSERT_EQ(expectedReading({ {'\r', 1}, {'\n', 2}, {'\n', 3} }), read(std::string("\r\n\r"), { .lineEnds = E8::Cr }));
    // bits off: the characters as they are
    ASSERT_EQ(expectedReading({ {0x85, 2}, {0x2029, 5}, {'\f', 6}, {'\r', 7} }), read(std::string("\xC2\x85\xE2\x80\xA9\f\r"), { .lineEnds = E8::CrLf }));
    // codeUnits: the byte 0x85 is NEL
    ASSERT_EQ(expectedReading({ {'a', 1}, {'\n', 2} }), read(std::string("a\x85"), { .lineEnds = E8::Nel, .codeUnits = true }));
    using E16 = NlDecodeLexer<std::u16string>::LineEnds;
    ASSERT_EQ(expectedReading({ {'a', 1}, {'\n', 2}, {'\n', 3}, {'\n', 4}, {0x1F600, 6}, {'\n', 8} }),
              read(std::u16string(u"a\r\u0085\u2029\U0001F600\r\n"), { .lineEnds = E16::Uts18 }));
    using E32 = NlDecodeLexer<std::u32string>::LineEnds;
    ASSERT_EQ(expectedReading({ {'\n', 1}, {0x2028, 2}, {'\n', 3} }), read(std::u32string(U"\u0085\u2028\f"), { .lineEnds = E32::Nel | E32::VtFf }));
}

// less(n) gives back a whole line end; the cut between '\r' and '\n' moves only when "\r\n" is one line end.
TEST(InputDecodingTest, LessKeepsLineEndsWhole) {
    using E8 = NlDecodeLexer<std::string>::LineEnds;
    const std::string text = "a\r\nb\xC2\x85" "c\xE2\x80\xA8";     // a: 0, \r\n: 1-2, b: 3, NEL: 4-5, c: 6, LS: 7-9
    ASSERT_EQ(1, lengthAfterLess(text, 2, { .lineEnds = E8::Uts18 }));
    ASSERT_EQ(2, lengthAfterLess(text, 2, { .lineEnds = E8::Cr }));
    ASSERT_EQ(1, lengthAfterLess(text, 2, { .lineEnds = E8::CrLf }));
    ASSERT_EQ(4, lengthAfterLess(text, 5, { .lineEnds = E8::Uts18 }));
    ASSERT_EQ(7, lengthAfterLess(text, 8, { .lineEnds = E8::Uts18 }));
    ASSERT_EQ(7, lengthAfterLess(text, 9, { .lineEnds = E8::Uts18 }));
    ASSERT_EQ(1, lengthAfterLess(std::string("a\xE2\x80\xA9"), 3, { .lineEnds = E8::LsPs }));
    std::u16string text16 = u"a\r\n\u2028";
    ASSERT_EQ(1, lengthAfterLess(text16, 2, { .lineEnds = NlDecodeLexer<std::u16string>::LineEnds::Uts18 }));
    ASSERT_EQ(3, lengthAfterLess(text16, 3, { .lineEnds = NlDecodeLexer<std::u16string>::LineEnds::Uts18 }));
}

// A BOM is an ordinary character.
TEST(InputDecodingTest, BomIsNotSkipped) {
    ASSERT_EQ((Reading{ { {0xFEFF, 3}, {'a', 4} }, { 3, 0 } }), read(std::string("\xEF\xBB\xBF" "a")));
    ASSERT_EQ((Reading{ { {0xFEFF, 1}, {'a', 2} }, { 1, 0 } }), read(std::u16string(u"\uFEFFa")));
}

// Trailing context gives back whole characters, of fixed (U+1F600) or variable (é+) length.
TEST(InputDecodingTest, TrailingContext) {
    using Lexer = NlDecodeTrailingLexer<std::string>;
    using L = Lexer::Lexeme;
    std::string text = "a\xC3\xA9\xC3\xA9" "b\xF0\x9F\x98\x80";
    Lexemes<Lexer> expected = { {L::a_before_e_, 1}, {L::e_, 2}, {L::e_, 2}, {L::b_before_grin_, 1}, {L::grin_, 4} };
    ASSERT_EQ(expected, lexAll<Lexer>(text));
}

// The recovery 'skip one char' skips one character, of any number of positions.
TEST(InputDecodingTest, SkipOneCharSkipsACharacter) {
    using Lexer = NlDecodeSkipOneLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::unknown_, 2}, {L::x_, 1} }), lexAll<Lexer>(std::string("\xC3\xA9x")));
    ASSERT_EQ((Lexemes<Lexer>{ {L::unknown_, 4}, {L::x_, 1} }), lexAll<Lexer>(std::string("\xF0\x9F\x98\x80x")));
    ASSERT_EQ((Lexemes<Lexer>{ {L::unknown_, 1}, {L::x_, 1} }), lexAll<Lexer>(std::string("\xFFx")));
    using Lexer16 = NlDecodeSkipOneLexer<std::u16string>;
    using L16 = Lexer16::Lexeme;
    ASSERT_EQ((Lexemes<Lexer16>{ {L16::unknown_, 2}, {L16::x_, 1} }), lexAll<Lexer16>(std::u16string(u"\U0001F600x")));
}

// Every sequence of 1 and 2 bytes, and every sequence of 3 and 4 boundary bytes, is read forward and backward as the
// reference decoder reads it.
TEST(InputDecodingTest, Utf8AgreesWithTheReference) {
    auto check = [](const std::string& text) {
        Reading expected = expectedReading(referenceUtf8(text));
        Reading actual = read(text);
        if (expected != actual)
        {
            ADD_FAILURE() << "bytes " << hex(text);
            return false;
        }
        return true;
    };
    for (int a = 0; a < 256; a++)
        ASSERT_TRUE(check(std::string(1, (char)a)));
    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            ASSERT_TRUE(check(std::string{ (char)a, (char)b }));
    const unsigned char boundaries[] = { 0x00, 0x7F, 0x80, 0x8F, 0x90, 0x9F, 0xA0, 0xBF, 0xC0, 0xC1, 0xC2, 0xDF, 0xE0, 0xE1,
                                         0xED, 0xEF, 0xF0, 0xF1, 0xF4, 0xF5, 0xFF };
    for (auto a : boundaries)
        for (auto b : boundaries)
            for (auto c : boundaries)
            {
                ASSERT_TRUE(check(std::string{ (char)a, (char)b, (char)c }));
                for (auto d : boundaries)
                    ASSERT_TRUE(check(std::string{ (char)a, (char)b, (char)c, (char)d }));
            }
}

// Every sequence of 1 to 3 units drawn from the BMP, high and low surrogate boundaries is read forward and backward as
// the reference decoder reads it.
template <typename String>
void checkUtf16AgreesWithTheReference()
{
    const unsigned values[] = { 0x0000, 0x0041, 0xD7FF, 0xE000, 0xFFFF, 0xD800, 0xDBFF, 0xDC00, 0xDFFF };
    using Unit = typename String::value_type;
    auto check = [](const String& text) {
        Reading expected = expectedReading(referenceUtf16(text));
        Reading actual = read(text);
        if (expected != actual)
        {
            ADD_FAILURE() << "units " << hex(text);
            return false;
        }
        return true;
    };
    for (auto a : values)
    {
        ASSERT_TRUE(check(String{ (Unit)a }));
        for (auto b : values)
        {
            ASSERT_TRUE(check(String{ (Unit)a, (Unit)b }));
            for (auto c : values)
                ASSERT_TRUE(check(String{ (Unit)a, (Unit)b, (Unit)c }));
        }
    }
}

TEST(InputDecodingTest, Utf16AgreesWithTheReference) {
    checkUtf16AgreesWithTheReference<std::u16string>();
    if constexpr (sizeof(wchar_t) == 2)
        checkUtf16AgreesWithTheReference<std::wstring>();
}
