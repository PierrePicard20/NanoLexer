// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlLineEndLexer.h>
#include <NlLineEndAnyLexer.h>
#include <NlLineEndLiteralLexer.h>
#include <NlLineEndContextsLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Rules r$: 'r' must be followed by a '\n', which is not part of the lexeme, or by the end of the input.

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

    using Main = NlLineEndLexer<std::string>;
    using L = Main::Lexeme;
    using Contexts = NlLineEndContextsLexer<std::string>;
    using C = Contexts::Lexeme;

    // The lexemes of NlLineEndContexts.nl and the actions run in its pushed contexts.
    void checkContexts(const std::string& text, const Lexemes<Contexts>& lexemes, const std::string& log, bool crlf = false)
    {
        Contexts lexer(text, {.lineEnds = crlf ? Contexts::LineEnds::CrLf : Contexts::LineEnds::None});
        EXPECT_EQ(lexemes, lexAll(lexer)) << text;
        EXPECT_EQ(log, lexer.getLog()) << text;
    }
}

// The line end counts as one character, the end of the input too: the order of the rules does not matter.
TEST(LineEndAnchorTest, WinsAtTheEndOfALineAndOfTheInput) {
    ASSERT_EQ((Lexemes<Main>{ {L::word_, "ab"}, {L::other_, " "}, {L::last_word_, "cd"}, {L::new_line_, "\n"}, {L::last_word_, "ef"} }),
              lexAll<Main>("ab cd\nef"));
    ASSERT_EQ((Lexemes<Main>{ {L::number_, "12"}, {L::other_, " "}, {L::last_number_, "34"}, {L::new_line_, "\n"}, {L::last_number_, "5"} }),
              lexAll<Main>("12 34\n5"));
}

// "=x$" and "=x\n" have the same length before a '\n': the first rule wins. At the end of the input, only the anchor matches.
TEST(LineEndAnchorTest, FirstRuleWinsAtEqualLength) {
    ASSERT_EQ((Lexemes<Main>{ {L::first_at_end_, "=x"}, {L::new_line_, "\n"}, {L::first_at_end_, "=x"} }), lexAll<Main>("=x\n=x"));
    ASSERT_EQ((Lexemes<Main>{ {L::before_anchor_, ":x\n"}, {L::anchor_after_, ":x"} }), lexAll<Main>(":x\n:x"));
}

// r can end with the '\n' itself: the longest match decides
TEST(LineEndAnchorTest, OptionalNewLineBeforeTheAnchor) {
    ASSERT_EQ((Lexemes<Main>{ {L::optional_newline_, "#a"} }), lexAll<Main>("#a"));
    ASSERT_EQ((Lexemes<Main>{ {L::optional_newline_, "#a\n"} }), lexAll<Main>("#a\n"));
    ASSERT_EQ((Lexemes<Main>{ {L::optional_newline_, "#a\n"}, {L::new_line_, "\n"} }), lexAll<Main>("#a\n\n"));
    ASSERT_EQ((Lexemes<Main>{ {L::optional_newline_, "#a"}, {L::new_line_, "\n"}, {L::last_word_, "b"} }), lexAll<Main>("#a\nb"));
}

// the end of the input belongs to no set, and is still reported once by eof
TEST(LineEndAnchorTest, EndOfInputIsNoCharacter) {
    ASSERT_EQ((Lexemes<Main>{ {L::other_, "?"} }), lexAll<Main>("?"));
    ASSERT_EQ((Lexemes<Main>{}), lexAll<Main>(""));
    const std::string text = "a";
    Main lexer(text);
    ASSERT_EQ(L::last_word_, lexer.lex());
    ASSERT_EQ(L::eof_, lexer.lex());
    ASSERT_EQ(L::eof_, lexer.lex());
}

// '$' knows '\r\n' only through the option lineEnds = CrLf
TEST(LineEndAnchorTest, CrLfLineEnd) {
    ASSERT_EQ((Lexemes<Main>{ {L::last_word_, "ab"}, {L::new_line_, "\r\n"}, {L::last_word_, "c"} }), lexAll<Main>("ab\r\nc", true));
    ASSERT_EQ((Lexemes<Main>{ {L::word_, "ab"}, {L::other_, "\r"}, {L::new_line_, "\n"}, {L::last_word_, "c"} }), lexAll<Main>("ab\r\nc", false));

    using Any = NlLineEndAnyLexer<std::string>;
    ASSERT_EQ((Lexemes<Any>{ {Any::Lexeme::line_, "abc"}, {Any::Lexeme::new_line_, "\r\n"} }), lexAll<Any>("abc\r\n", true));
    ASSERT_EQ((Lexemes<Any>{ {Any::Lexeme::line_, "abc\r"}, {Any::Lexeme::new_line_, "\n"} }), lexAll<Any>("abc\r\n", false));
    ASSERT_EQ((Lexemes<Any>{ {Any::Lexeme::line_, "abc\r"} }), lexAll<Any>("abc\r", true));   // a lone '\r' is no line end
}

// NlLineEndLiteral.nl: only the last character of a rule is the anchor
TEST(LineEndAnchorTest, OrdinaryDollar) {
    using Lexer = NlLineEndLiteralLexer<std::string>;
    using D = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {D::middle_, "a$"}, {D::middle_, "b"}, {D::before_slash_, "c$"}, {D::letter_, "d"}, {D::parenthesis_, "e$"},
                               {D::escaped_, "f$"}, {D::quoted_, "g$"}, {D::bracket_, "h$"}, {D::letter_, "x"} }),
              lexAll<Lexer>("a$bc$de$f$g$h$x"));
    ASSERT_EQ((Lexemes<Lexer>{ {D::dollar_at_end_, "$"}, {D::new_line_, "\n"}, {D::unknown_, "$x"}, {D::dollar_at_end_, "$"} }),
              lexAll<Lexer>("$\n$x$"));
}

// A pop rule: the '\n' is read by the main context.
TEST(LineEndAnchorTest, PopRule) {
    checkContexts("//ab c\nd", { {C::comment_, "//ab c"}, {C::new_line_, "\n"}, {C::word_, "d"} }, "text://ab c|");
    checkContexts("//ab c", { {C::comment_, "//ab c"} }, "text://ab c|");
    checkContexts("//ab\r\n", { {C::comment_, "//ab"}, {C::new_line_, "\r\n"} }, "text://ab|", true);
    checkContexts("{#a", { {C::block_, "{#a"} }, "optional:{#a|");
    checkContexts("{#a\n", { {C::block_, "{#a\n"} }, "optional:{#a\n|");
    checkContexts("{#a\nb", { {C::block_, "{#a"}, {C::new_line_, "\n"}, {C::word_, "b"} }, "optional:{#a|");
}

// A plain rule of a pushed context gives the '\n' back to the next match. At the end of the input, its action runs, then
// the context fails as usual. (The action of "[a-z]+" sees the character that ended its match, as for any plain rule
// without line end.)
TEST(LineEndAnchorTest, PlainRulesOfPushedContext) {
    checkContexts("{a b\nc}", { {C::block_, "{a b\nc}"} }, "word:{a |other:{a |last:{a b|newline:{a b\n|word:{a b\nc}|");
    checkContexts("{a b", { {C::unknown_, "{a b"} }, "word:{a |other:{a |last:{a b|");
    // only the anchor matches at the end of the input, while the other rule, the first one, wins before a '\n'
    checkContexts("{=x\n}", { {C::block_, "{=x\n}"} }, "with_newline:{=x\n|");
    checkContexts("{=x", { {C::unknown_, "{=x"} }, "anchor_after:{=x|");
}

// A pushing rule: the pushed context reads the '\n'. At the end of the input it has nothing to read, so the push fails:
// back to a shorter lexeme, if any, without the effects of the pushed context.
TEST(LineEndAnchorTest, PushingRule) {
    checkContexts("<a\nb", { {C::tag_at_end_, "<a\n"}, {C::word_, "b"} }, "read:<a\n|");
    checkContexts("<a", { {C::tag_, "<a"} }, "");
    checkContexts(">\n", { {C::close_at_end_, ">\n"} }, "read:>\n|");
    checkContexts(">", { {C::unknown_, ">"} }, "fail:>|");
    checkContexts("{!\n}", { {C::block_, "{!\n}"} }, "read:{!\n|push:{!\n|");
    checkContexts("{!", { {C::unknown_, "{!"} }, "fail:{!|");
}
