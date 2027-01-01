// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlLineEndsLexer.h>
#include <NlCrlfRulesLexer.h>
#include <NlCrlfPushLexer.h>
#include <NlCrlfSkipOneLexer.h>
#include <NlCrlfRollbackLexer.h>
#include <NlLineStartLexer.h>
#include <NlLineEndLexer.h>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Option lineEnds of the constructor of the generated lexers: the line ends it chooses are read as a single '\n'.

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

    // Lexes a text of any string type with the given options; returns each lexeme with its match string.
    template <template <typename> class LexerT, typename String>
    std::vector<std::pair<typename LexerT<String>::Lexeme, String>> lexAny(const String& text, typename LexerT<String>::Options options)
    {
        LexerT<String> lexer(text, options);
        std::vector<std::pair<typename LexerT<String>::Lexeme, String>> lexemes;
        for (auto lex = lexer.lex(); lex != LexerT<String>::Lexeme::eof_; lex = lexer.lex())
        {
            EXPECT_EQ((int)lexer.getMatchString().size(), lexer.getMatchLength());
            lexemes.emplace_back(lex, String(lexer.getMatchString()));
        }
        return lexemes;
    }

    template <typename Lexer>
    Lexemes<Lexer> lexAll(const std::string& text, typename Lexer::LineEnds lineEnds)
    {
        Lexer lexer(text, {.lineEnds = lineEnds});
        return lexAll(lexer);
    }
}

// NlLineEnds.nl: ".+" and "\n".
TEST(LineEndsOptionTest, CrlfIsReadAsNewline) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "abc"}, {L::new_line_, "\r\n"}, {L::text_, "def"} }), lexAll<Lexer>("abc\r\ndef", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::new_line_, "\r\n"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("\r\n\r\n", Lexer::LineEnds::CrLf));
}

TEST(LineEndsOptionTest, CrlfIsTwoCharactersByDefault) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    const Lexemes<Lexer> expected{ {L::text_, "abc\r"}, {L::new_line_, "\n"}, {L::text_, "def"} };
    ASSERT_EQ(expected, lexAll<Lexer>("abc\r\ndef", Lexer::LineEnds::None));
    std::string text = "abc\r\ndef";
    Lexer lexer(text);
    ASSERT_EQ(expected, lexAll(lexer));
}

TEST(LineEndsOptionTest, LoneCrAndLoneLfAreReadAsUsual) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\rb"} }), lexAll<Lexer>("a\rb", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\r"} }), lexAll<Lexer>("a\r", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "\r"} }), lexAll<Lexer>("\r", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a"}, {L::new_line_, "\n"}, {L::text_, "b"} }), lexAll<Lexer>("a\nb", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "\r"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("\r\r\n", Lexer::LineEnds::CrLf));
}

TEST(LineEndsOptionTest, WideStringInput) {
    using Lexer = NlLineEndsLexer<std::wstring>;
    using L = Lexer::Lexeme;
    const std::wstring text = L"abc\r\ndef\r";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
    const std::vector<std::pair<L, std::wstring>> expected = { {L::text_, L"abc"}, {L::new_line_, L"\r\n"}, {L::text_, L"def\r"}, {L::eof_, L""} };
    for (const auto& [lexeme, str] : expected)
    {
        ASSERT_EQ(lexeme, lexer.lex());
        ASSERT_TRUE(str == lexer.getMatchString());
        ASSERT_EQ((int)str.size(), lexer.getMatchLength());
    }
}

// NlCrlfRules.nl: the rule "\r\n" matches no line end any more, "\n|(\r\n)" still does.
TEST(LineEndsOptionTest, RulesRequiringCrBeforeLfAreDisabled) {
    using Lexer = NlCrlfRulesLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::crlf_, "\r\n"}, {L::end_of_line_, ";\r\n"}, {L::end_of_line_, ";\n"} }),
              lexAll<Lexer>("a\r\n;\r\n;\n", Lexer::LineEnds::None));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::unknown_, "\r\n"}, {L::end_of_line_, ";\r\n"}, {L::end_of_line_, ";\n"} }),
              lexAll<Lexer>("a\r\n;\r\n;\n", Lexer::LineEnds::CrLf));
    // the only text it still matches: a lone "\r", then a line end
    ASSERT_EQ((Lexemes<Lexer>{ {L::crlf_, "\r\r\n"} }), lexAll<Lexer>("\r\r\n", Lexer::LineEnds::CrLf));
}

// NlCrlfPush.nl: the match of "<+" ends on the "\r\n", which is given back to Tag: Tag reads one "\n", and no "\r"
// (which would count 100). That both positions are given back is not observable here: giving back the '\n' only would
// lex the same.
TEST(LineEndsOptionTest, PushingRuleOfMainContextGivesBackThePair) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "<<\r\n>a";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
    ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, "<<\r\n>"}, {L::word_, "a"} }), lexAll(lexer));
    ASSERT_EQ(1, lexer.getLines());
}

// A lone "\n" given back is one position, even when a "\r" that does not belong to it is in the lexeme.
TEST(LineEndsOptionTest, PushingRuleGivesBackALoneCharacter) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    for (const auto& [text, lines] : std::vector<std::pair<std::string, int>>{ {"<\n>", 1}, {"<\r>", 100}, {"<\r\r\n>", 101} })
    {
        Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
        ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, text} }), lexAll(lexer));
        ASSERT_EQ(lines, lexer.getLines());
    }
}

// NlCrlfPush.nl: same for "@+", a pushing rule of the pushed context Tag; Word needs the "\n" given back to pop.
TEST(LineEndsOptionTest, PushingRuleOfPushedContextGivesBackThePair) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "<@@\r\nx\r\n>a";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
    ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, "<@@\r\nx\r\n>"}, {L::word_, "a"} }), lexAll(lexer));
    ASSERT_EQ(1, lexer.getWords());
    ASSERT_EQ(1, lexer.getLines());
}

// NlCrlfRollback.nl: the lexer reads past its last accept over a "\r\n" and comes back to the accept, itself before or
// after other "\r\n".
TEST(LineEndsOptionTest, RollbackOverCrlfRestoresThePosition) {
    using Lexer = NlCrlfRollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "ab"}, {L::new_line_, "\r\n"}, {L::word_, "c"} }), lexAll<Lexer>("ab\r\nc", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::paragraph_, "ab\r\n\r\n"}, {L::new_line_, "\r\n"}, {L::word_, "c"} }),
              lexAll<Lexer>("ab\r\n\r\n\r\nc", Lexer::LineEnds::CrLf));
}

// NlCrlfSkipOne.nl (%recovery char): "\n" alone matches no rule, and is unknown even when the attempt read further.
TEST(LineEndsOptionTest, SkipOneCharSkipsThePair) {
    using Lexer = NlCrlfSkipOneLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::unknown_, "\r\n"}, {L::word_, "b"}, {L::unknown_, "\r\n"}, {L::unknown_, "?"}, {L::bang_, "\r\n!"}, {L::unknown_, "\r\n"} }),
              lexAll<Lexer>("a\r\nb\r\n?\r\n!\r\n", Lexer::LineEnds::CrLf));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::cr_, "\r"}, {L::unknown_, "\n"}, {L::word_, "b"} }), lexAll<Lexer>("a\r\nb", Lexer::LineEnds::None));
}

// Cr: a '\r' not followed by '\n' is a line end; without CrLf, the '\r' of "\r\n" is an ordinary character.
TEST(LineEndsOptionTest, LoneCrIsReadAsNewline) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a"}, {L::new_line_, "\r"}, {L::text_, "b"}, {L::new_line_, "\r"} }), lexAll<Lexer>("a\rb\r", Lexer::LineEnds::Cr));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\r"}, {L::new_line_, "\n"}, {L::text_, "b"} }), lexAll<Lexer>("a\r\nb", Lexer::LineEnds::Cr));
    ASSERT_EQ((Lexemes<Lexer>{ {L::new_line_, "\r"}, {L::new_line_, "\r\n"}, {L::new_line_, "\n"} }), lexAll<Lexer>("\r\r\n\n", Lexer::LineEnds::Ascii));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\rb"} }), lexAll<Lexer>("a\rb", Lexer::LineEnds::CrLf));
}

// Nel, LsPs, VtFf: a single character read as '\n', whatever its number of positions; the match keeps it.
TEST(LineEndsOptionTest, OneCharacterLineEndsAreReadAsNewline) {
    using L = NlLineEndsLexer<std::string>::Lexeme;
    using E8 = NlLineEndsLexer<std::string>::LineEnds;
    using E16 = NlLineEndsLexer<std::u16string>::LineEnds;
    using EW = NlLineEndsLexer<std::wstring>::LineEnds;
    using E32 = NlLineEndsLexer<std::u32string>::LineEnds;
    using L16 = NlLineEndsLexer<std::u16string>::Lexeme;
    using LW = NlLineEndsLexer<std::wstring>::Lexeme;
    using L32 = NlLineEndsLexer<std::u32string>::Lexeme;
    using V8 = std::vector<std::pair<L, std::string>>;
    // decoded UTF-8: NEL is 2 positions, LS and PS 3
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\xC2\x85"}, {L::text_, "b"} }), lexAny<NlLineEndsLexer>(std::string("a\xC2\x85" "b"), { .lineEnds = E8::Nel }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\xE2\x80\xA8"}, {L::text_, "b"}, {L::new_line_, "\xE2\x80\xA9"} }),
              lexAny<NlLineEndsLexer>(std::string("a\xE2\x80\xA8" "b\xE2\x80\xA9"), { .lineEnds = E8::LsPs }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\v"}, {L::text_, "b"}, {L::new_line_, "\f"} }), lexAny<NlLineEndsLexer>(std::string("a\vb\f"), { .lineEnds = E8::VtFf }));
    // UTF-16 and UTF-32: one position each
    ASSERT_EQ((std::vector<std::pair<L16, std::u16string>>{ {L16::text_, u"a"}, {L16::new_line_, u"\u2028"}, {L16::text_, u"b"}, {L16::new_line_, u"\u0085"} }),
              lexAny<NlLineEndsLexer>(std::u16string(u"a\u2028b\u0085"), { .lineEnds = E16::LsPs | E16::Nel }));
    ASSERT_EQ((std::vector<std::pair<LW, std::wstring>>{ {LW::text_, L"a"}, {LW::new_line_, L"\x85"}, {LW::text_, L"b"} }), lexAny<NlLineEndsLexer>(std::wstring(L"a\x85" L"b"), { .lineEnds = EW::CSharp }));
    ASSERT_EQ((std::vector<std::pair<L32, std::u32string>>{ {L32::text_, U"a"}, {L32::new_line_, U"\u2029"}, {L32::text_, U"b"}, {L32::new_line_, U"\f"} }),
              lexAny<NlLineEndsLexer>(std::u32string(U"a\u2029b\f"), { .lineEnds = E32::Uts18 }));
}

// A character whose bit is off stays an ordinary character for '.'.
TEST(LineEndsOptionTest, LineEndsNotChosenAreOrdinary) {
    using L = NlLineEndsLexer<std::string>::Lexeme;
    using E = NlLineEndsLexer<std::string>::LineEnds;
    using V8 = std::vector<std::pair<L, std::string>>;
    const std::string text = "a\r\xC2\x85\xE2\x80\xA8\xE2\x80\xA9\v\fb";
    ASSERT_EQ((V8{ {L::text_, text} }), lexAny<NlLineEndsLexer>(text, { .lineEnds = E::CrLf }));
    ASSERT_EQ((V8{ {L::text_, text} }), lexAny<NlLineEndsLexer>(text, {}));
    // EcmaScript: CR, LS and PS, not NEL, VT, FF
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\r"}, {L::text_, "\xC2\x85"}, {L::new_line_, "\xE2\x80\xA8"}, {L::new_line_, "\xE2\x80\xA9"}, {L::text_, "\v\fb"} }),
              lexAny<NlLineEndsLexer>(text, { .lineEnds = E::EcmaScript }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\r"}, {L::new_line_, "\xC2\x85"}, {L::new_line_, "\xE2\x80\xA8"}, {L::new_line_, "\xE2\x80\xA9"}, {L::text_, "\v\fb"} }),
              lexAny<NlLineEndsLexer>(text, { .lineEnds = E::CSharp }));
}

// The mask applies to the character as read: with codeUnits, the byte 0x85 is NEL; decoded, it is not a character
// U+0085 but the invalid byte U+DC85.
TEST(LineEndsOptionTest, NelByteWithCodeUnits) {
    using L = NlLineEndsLexer<std::string>::Lexeme;
    using E = NlLineEndsLexer<std::string>::LineEnds;
    using V8 = std::vector<std::pair<L, std::string>>;
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\x85"}, {L::text_, "b"} }), lexAny<NlLineEndsLexer>(std::string("a\x85" "b"), { .lineEnds = E::Nel, .codeUnits = true }));
    ASSERT_EQ((V8{ {L::text_, "a\x85" "b"} }), lexAny<NlLineEndsLexer>(std::string("a\x85" "b"), { .lineEnds = E::Nel }));
    ASSERT_EQ((V8{ {L::text_, "a\x85" "b"} }), lexAny<NlLineEndsLexer>(std::string("a\x85" "b"), { .lineEnds = E::Ascii, .codeUnits = true }));
}

// NlLineStart.nl: ^#[a-z]+ is a directive, [a-z#]+ a text. A match starts a line after any line end of the mask.
TEST(LineEndsOptionTest, LineStartFollowsTheMask) {
    using L = NlLineStartLexer<std::string>::Lexeme;
    using E = NlLineStartLexer<std::string>::LineEnds;
    using V8 = std::vector<std::pair<L, std::string>>;
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\r"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\r#b"), { .lineEnds = E::Cr }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::unknown_, "\r"}, {L::text_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\r#b"), { .lineEnds = E::CrLf }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\r\n"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\r\n#b"), { .lineEnds = E::Ascii }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\xC2\x85"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\xC2\x85#b"), { .lineEnds = E::Nel }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\xE2\x80\xA9"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\xE2\x80\xA9#b"), { .lineEnds = E::LsPs }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\f"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\f#b"), { .lineEnds = E::VtFf }));
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::new_line_, "\x85"}, {L::directive_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\x85#b"), { .lineEnds = E::Nel, .codeUnits = true }));
    // not a line end: no line start after it
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::unknown_, "\xC2\x85"}, {L::text_, "#b"} }), lexAny<NlLineStartLexer>(std::string("a\xC2\x85#b"), { .lineEnds = E::EcmaScript }));
    // a '\xC2' before the U+2028 does not make it NEL
    ASSERT_EQ((V8{ {L::text_, "a"}, {L::unknown_, "\xC2"}, {L::new_line_, "\xE2\x80\xA8"}, {L::directive_, "#b"} }),
              lexAny<NlLineStartLexer>(std::string("a\xC2\xE2\x80\xA8#b"), { .lineEnds = E::Uts18 }));
    using L16 = NlLineStartLexer<std::u16string>::Lexeme;
    using E16 = NlLineStartLexer<std::u16string>::LineEnds;
    ASSERT_EQ((std::vector<std::pair<L16, std::u16string>>{ {L16::text_, u"a"}, {L16::new_line_, u"\u2028"}, {L16::directive_, u"#b"}, {L16::new_line_, u"\u0085"}, {L16::directive_, u"#c"} }),
              lexAny<NlLineStartLexer>(std::u16string(u"a\u2028#b\u0085#c"), { .lineEnds = E16::CSharp }));
    using L32 = NlLineStartLexer<std::u32string>::Lexeme;
    using E32 = NlLineStartLexer<std::u32string>::LineEnds;
    ASSERT_EQ((std::vector<std::pair<L32, std::u32string>>{ {L32::text_, U"a"}, {L32::new_line_, U"\v"}, {L32::directive_, U"#b"} }),
              lexAny<NlLineStartLexer>(std::u32string(U"a\v#b"), { .lineEnds = E32::Uts18 }));
}

// NlLineEnd.nl: [a-z]+$ is a last word, [a-z]+ a word, . other. '$' matches before any line end of the mask, which is
// given back whole.
TEST(LineEndsOptionTest, LineEndAnchorFollowsTheMask) {
    using L = NlLineEndLexer<std::string>::Lexeme;
    using E = NlLineEndLexer<std::string>::LineEnds;
    using V8 = std::vector<std::pair<L, std::string>>;
    ASSERT_EQ((V8{ {L::last_word_, "ab"}, {L::new_line_, "\r"}, {L::last_word_, "cd"} }), lexAny<NlLineEndLexer>(std::string("ab\rcd"), { .lineEnds = E::Cr }));
    ASSERT_EQ((V8{ {L::word_, "ab"}, {L::other_, "\r"}, {L::new_line_, "\n"}, {L::last_word_, "cd"} }), lexAny<NlLineEndLexer>(std::string("ab\r\ncd"), { .lineEnds = E::Cr }));
    ASSERT_EQ((V8{ {L::last_word_, "ab"}, {L::new_line_, "\r\n"}, {L::last_word_, "cd"}, {L::new_line_, "\r"} }), lexAny<NlLineEndLexer>(std::string("ab\r\ncd\r"), { .lineEnds = E::Ascii }));
    ASSERT_EQ((V8{ {L::last_word_, "ab"}, {L::new_line_, "\xC2\x85"}, {L::word_, "cd"}, {L::other_, "\xE2\x80\xA8"} }),
              lexAny<NlLineEndLexer>(std::string("ab\xC2\x85" "cd\xE2\x80\xA8"), { .lineEnds = E::Nel }));
    ASSERT_EQ((V8{ {L::last_word_, "ab"}, {L::new_line_, "\xE2\x80\xA8"}, {L::last_word_, "cd"}, {L::new_line_, "\f"} }),
              lexAny<NlLineEndLexer>(std::string("ab\xE2\x80\xA8" "cd\f"), { .lineEnds = E::Uts18 }));
    ASSERT_EQ((V8{ {L::last_word_, "ab"}, {L::new_line_, "\x85"}, {L::last_word_, "cd"} }), lexAny<NlLineEndLexer>(std::string("ab\x85" "cd"), { .lineEnds = E::Nel, .codeUnits = true }));
    using L16 = NlLineEndLexer<std::u16string>::Lexeme;
    using E16 = NlLineEndLexer<std::u16string>::LineEnds;
    ASSERT_EQ((std::vector<std::pair<L16, std::u16string>>{ {L16::last_word_, u"ab"}, {L16::new_line_, u"\u2029"}, {L16::word_, u"cd"}, {L16::other_, u"\u0085"} }),
              lexAny<NlLineEndLexer>(std::u16string(u"ab\u2029cd\u0085"), { .lineEnds = E16::EcmaScript }));
    using L32 = NlLineEndLexer<std::u32string>::Lexeme;
    using E32 = NlLineEndLexer<std::u32string>::LineEnds;
    ASSERT_EQ((std::vector<std::pair<L32, std::u32string>>{ {L32::last_word_, U"ab"}, {L32::new_line_, U"\u0085"}, {L32::last_word_, U"cd"} }),
              lexAny<NlLineEndLexer>(std::u32string(U"ab\u0085" U"cd"), { .lineEnds = E32::CSharp }));
}

// Every line end, under every bit alone and every ready-made combination, in the three sizes of CharT: '.', '^' and '$'
// see it as '\n' exactly when the mask chooses it. The expected choice comes from the table of the bits, written here.
namespace
{
    // The line ends, as code points.
    const std::vector<std::u32string> allLineEnds = { U"\r", U"\r\n", U"\u0085", U"\u2028", U"\u2029", U"\v", U"\f" };

    // The masks under test, each with the line ends it chooses, by their index in allLineEnds.
    struct MaskCase { const char* name; unsigned mask; std::vector<int> chosen; };
    const std::vector<MaskCase> maskCases = {
        { "None", 0, {} },
        { "CrLf", 1, { 1 } },
        { "Cr", 2, { 0 } },
        { "Nel", 4, { 2 } },
        { "LsPs", 8, { 3, 4 } },
        { "VtFf", 16, { 5, 6 } },
        { "Ascii", 1 | 2, { 0, 1 } },
        { "EcmaScript", 1 | 2 | 8, { 0, 1, 3, 4 } },
        { "CSharp", 1 | 2 | 4 | 8, { 0, 1, 2, 3, 4 } },
        { "Uts18", 31, { 0, 1, 2, 3, 4, 5, 6 } },
    };

    // Encodes code points of the BMP in the encoding the lexer of String decodes: UTF-8, UTF-16 or UTF-32.
    template <typename String>
    String encode(const std::u32string& text)
    {
        String s;
        for (char32_t c : text)
        {
            using C = typename String::value_type;
            if constexpr (sizeof(C) == 1)
            {
                if (c < 0x80)
                    s += C(c);
                else if (c < 0x800)
                    s += C(0xC0 | (c >> 6)), s += C(0x80 | (c & 0x3F));
                else
                    s += C(0xE0 | (c >> 12)), s += C(0x80 | ((c >> 6) & 0x3F)), s += C(0x80 | (c & 0x3F));
            }
            else
                s += C(c);
        }
        return s;
    }

    // Each lexeme of the whole text, as its name and its match string.
    template <template <typename> class LexerT, typename String>
    std::vector<std::pair<std::string, String>> lexNames(const String& text, unsigned mask)
    {
        LexerT<String> lexer(text, { .lineEnds = typename LexerT<String>::LineEnds(mask) });
        std::vector<std::pair<std::string, String>> lexemes;
        for (auto lex = lexer.lex(); lex != LexerT<String>::Lexeme::eof_; lex = lexer.lex())
            lexemes.emplace_back(lexer.getLexemeName(lex), String(lexer.getMatchString()));
        return lexemes;
    }

    template <typename String>
    void checkAllMasks()
    {
        using Names = std::vector<std::pair<std::string, String>>;
        for (const auto& maskCase : maskCases)
            for (int i = 0; i < (int)allLineEnds.size(); i++)
            {
                SCOPED_TRACE(std::string(maskCase.name) + ", line end " + std::to_string(i));
                const bool chosen = std::find(maskCase.chosen.begin(), maskCase.chosen.end(), i) != maskCase.chosen.end();
                const String e = encode<String>(allLineEnds[i]);
                const bool crlf = i == 1;
                const String cr = encode<String>(U"\r"), lf = encode<String>(U"\n");
                // NlLineEnds.nl: '.' and '\n'
                Names dot = chosen ? Names{ {"text", encode<String>(U"ab")}, {"new_line", e}, {"text", encode<String>(U"cd")} }
                          : crlf ? Names{ {"text", encode<String>(U"ab\r")}, {"new_line", lf}, {"text", encode<String>(U"cd")} }
                          : Names{ {"text", encode<String>(U"ab") + e + encode<String>(U"cd")} };
                ASSERT_EQ(dot, (lexNames<NlLineEndsLexer>(encode<String>(U"ab") + e + encode<String>(U"cd"), maskCase.mask)));
                // NlLineEnd.nl: '$'
                Names dollar = chosen ? Names{ {"last_word", encode<String>(U"ab")}, {"new_line", e}, {"last_word", encode<String>(U"cd")} }
                             : crlf ? Names{ {"word", encode<String>(U"ab")}, {"other", cr}, {"new_line", lf}, {"last_word", encode<String>(U"cd")} }
                             : Names{ {"word", encode<String>(U"ab")}, {"other", e}, {"last_word", encode<String>(U"cd")} };
                ASSERT_EQ(dollar, (lexNames<NlLineEndLexer>(encode<String>(U"ab") + e + encode<String>(U"cd"), maskCase.mask)));
                // NlLineStart.nl: '^'
                Names caret = chosen ? Names{ {"text", encode<String>(U"a")}, {"new_line", e}, {"directive", encode<String>(U"#b")} }
                            : crlf ? Names{ {"text", encode<String>(U"a")}, {"unknown", cr}, {"new_line", lf}, {"directive", encode<String>(U"#b")} }
                            : Names{ {"text", encode<String>(U"a")}, {"unknown", e}, {"text", encode<String>(U"#b")} };
                ASSERT_EQ(caret, (lexNames<NlLineStartLexer>(encode<String>(U"a") + e + encode<String>(U"#b"), maskCase.mask)));
            }
    }
}

TEST(LineEndsOptionTest, EveryMaskInUtf8) { checkAllMasks<std::string>(); }
TEST(LineEndsOptionTest, EveryMaskInUtf16) { checkAllMasks<std::u16string>(); }
TEST(LineEndsOptionTest, EveryMaskInWideString) { checkAllMasks<std::wstring>(); }
TEST(LineEndsOptionTest, EveryMaskInUtf32) { checkAllMasks<std::u32string>(); }
