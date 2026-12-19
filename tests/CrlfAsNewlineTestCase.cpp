#include <gtest/gtest.h>
#include <NlLineEndsLexer.h>
#include <NlCrlfRulesLexer.h>
#include <NlCrlfPushLexer.h>
#include <NlCrlfSkipOneLexer.h>
#include <NlCrlfRollbackLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Option crlfAsNewline of the constructor of the generated lexers: "\r\n" is read as a single '\n'.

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

    template <typename Lexer>
    Lexemes<Lexer> lexAll(const std::string& text, bool crlfAsNewline)
    {
        Lexer lexer(text, {.crlfAsNewline = crlfAsNewline});
        return lexAll(lexer);
    }
}

// NlLineEnds.nl: ".+" and "\n".
TEST(CrlfAsNewlineTest, CrlfIsReadAsNewline) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "abc"}, {L::new_line_, "\r\n"}, {L::text_, "def"} }), lexAll<Lexer>("abc\r\ndef", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::new_line_, "\r\n"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("\r\n\r\n", true));
}

TEST(CrlfAsNewlineTest, CrlfIsTwoCharactersByDefault) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    const Lexemes<Lexer> expected{ {L::text_, "abc\r"}, {L::new_line_, "\n"}, {L::text_, "def"} };
    ASSERT_EQ(expected, lexAll<Lexer>("abc\r\ndef", false));
    std::string text = "abc\r\ndef";
    Lexer lexer(text);
    ASSERT_EQ(expected, lexAll(lexer));
}

TEST(CrlfAsNewlineTest, LoneCrAndLoneLfAreReadAsUsual) {
    using Lexer = NlLineEndsLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\rb"} }), lexAll<Lexer>("a\rb", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a\r"} }), lexAll<Lexer>("a\r", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "\r"} }), lexAll<Lexer>("\r", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "a"}, {L::new_line_, "\n"}, {L::text_, "b"} }), lexAll<Lexer>("a\nb", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::text_, "\r"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("\r\r\n", true));
}

TEST(CrlfAsNewlineTest, WideStringInput) {
    using Lexer = NlLineEndsLexer<std::wstring>;
    using L = Lexer::Lexeme;
    const std::wstring text = L"abc\r\ndef\r";
    Lexer lexer(text, {.crlfAsNewline = true});
    const std::vector<std::pair<L, std::wstring>> expected = { {L::text_, L"abc"}, {L::new_line_, L"\r\n"}, {L::text_, L"def\r"}, {L::eof_, L""} };
    for (const auto& [lexeme, str] : expected)
    {
        ASSERT_EQ(lexeme, lexer.lex());
        ASSERT_TRUE(str == lexer.getMatchString());
        ASSERT_EQ((int)str.size(), lexer.getMatchLength());
    }
}

// NlCrlfRules.nl: the rule "\r\n" matches no line end any more, "\n|(\r\n)" still does.
TEST(CrlfAsNewlineTest, RulesRequiringCrBeforeLfAreDisabled) {
    using Lexer = NlCrlfRulesLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::crlf_, "\r\n"}, {L::end_of_line_, ";\r\n"}, {L::end_of_line_, ";\n"} }),
              lexAll<Lexer>("a\r\n;\r\n;\n", false));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::unknown_, "\r\n"}, {L::end_of_line_, ";\r\n"}, {L::end_of_line_, ";\n"} }),
              lexAll<Lexer>("a\r\n;\r\n;\n", true));
    // the only text it still matches: a lone "\r", then a line end
    ASSERT_EQ((Lexemes<Lexer>{ {L::crlf_, "\r\r\n"} }), lexAll<Lexer>("\r\r\n", true));
}

// NlCrlfPush.nl: the match of "<+" ends on the "\r\n", which is given back to Tag: Tag reads one "\n", and no "\r"
// (which would count 100). That both positions are given back is not observable here: giving back the '\n' only would
// lex the same.
TEST(CrlfAsNewlineTest, PushingRuleOfMainContextGivesBackThePair) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "<<\r\n>a";
    Lexer lexer(text, {.crlfAsNewline = true});
    ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, "<<\r\n>"}, {L::word_, "a"} }), lexAll(lexer));
    ASSERT_EQ(1, lexer.getLines());
}

// A lone "\n" given back is one position, even when a "\r" that does not belong to it is in the lexeme.
TEST(CrlfAsNewlineTest, PushingRuleGivesBackALoneCharacter) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    for (const auto& [text, lines] : std::vector<std::pair<std::string, int>>{ {"<\n>", 1}, {"<\r>", 100}, {"<\r\r\n>", 101} })
    {
        Lexer lexer(text, {.crlfAsNewline = true});
        ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, text} }), lexAll(lexer));
        ASSERT_EQ(lines, lexer.getLines());
    }
}

// NlCrlfPush.nl: same for "@+", a pushing rule of the pushed context Tag; Word needs the "\n" given back to pop.
TEST(CrlfAsNewlineTest, PushingRuleOfPushedContextGivesBackThePair) {
    using Lexer = NlCrlfPushLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "<@@\r\nx\r\n>a";
    Lexer lexer(text, {.crlfAsNewline = true});
    ASSERT_EQ((Lexemes<Lexer>{ {L::_lexeme_1_, "<@@\r\nx\r\n>"}, {L::word_, "a"} }), lexAll(lexer));
    ASSERT_EQ(1, lexer.getWords());
    ASSERT_EQ(1, lexer.getLines());
}

// NlCrlfRollback.nl: the lexer reads past its last accept over a "\r\n" and comes back to the accept, itself before or
// after other "\r\n".
TEST(CrlfAsNewlineTest, RollbackOverCrlfRestoresThePosition) {
    using Lexer = NlCrlfRollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "ab"}, {L::new_line_, "\r\n"}, {L::word_, "c"} }), lexAll<Lexer>("ab\r\nc", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::paragraph_, "ab\r\n\r\n"}, {L::new_line_, "\r\n"}, {L::word_, "c"} }),
              lexAll<Lexer>("ab\r\n\r\n\r\nc", true));
}

// NlCrlfSkipOne.nl (%recovery char): "\n" alone matches no rule, and is unknown even when the attempt read further.
TEST(CrlfAsNewlineTest, SkipOneCharSkipsThePair) {
    using Lexer = NlCrlfSkipOneLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::unknown_, "\r\n"}, {L::word_, "b"}, {L::unknown_, "\r\n"}, {L::unknown_, "?"}, {L::bang_, "\r\n!"}, {L::unknown_, "\r\n"} }),
              lexAll<Lexer>("a\r\nb\r\n?\r\n!\r\n", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::cr_, "\r"}, {L::unknown_, "\n"}, {L::word_, "b"} }), lexAll<Lexer>("a\r\nb", false));
}
