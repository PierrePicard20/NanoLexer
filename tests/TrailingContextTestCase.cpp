#include <gtest/gtest.h>
#include <NlTrailingLexer.h>
#include <NlTrailingContextsLexer.h>
#include <NlTrailingRollbackLexer.h>
#include <NlTrailingCrlfLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Rules r/s: 's' must follow 'r', is not part of the lexeme and is read again by the next match.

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
    Lexemes<Lexer> lexAll(const std::string& text, bool crlf = false)
    {
        Lexer lexer(text, {.lineEnds = crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None});
        return lexAll(lexer);
    }

    using Contexts = NlTrailingContextsLexer<std::string>;
    using C = Contexts::Lexeme;

    // The lexemes of NlTrailingContexts.nl and the actions run in its pushed contexts.
    void checkContexts(const std::string& text, const Lexemes<Contexts>& lexemes, const std::string& log)
    {
        Contexts lexer(text);
        EXPECT_EQ(lexemes, lexAll(lexer)) << text;
        EXPECT_EQ(log, lexer.getLog()) << text;
    }
}

// NlTrailing.nl: the length compared with the other rules is the one of r s, the lexeme is r.
TEST(TrailingContextTest, RangeBounds) {
    using Lexer = NlTrailingLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::bound_, "1"}, {L::dots_, ".."}, {L::integer_, "2"} }), lexAll<Lexer>("1..2"));
    ASSERT_EQ((Lexemes<Lexer>{ {L::number_, "1.5"} }), lexAll<Lexer>("1.5"));
    ASSERT_EQ((Lexemes<Lexer>{ {L::bound_, "123"}, {L::dots_, ".."} }), lexAll<Lexer>("123.."));
    ASSERT_EQ((Lexemes<Lexer>{ {L::number_, "1."} }), lexAll<Lexer>("1."));
}

TEST(TrailingContextTest, KeywordBeforeParenthesis) {
    using Lexer = NlTrailingLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::if_call_, "if"}, {L::open_, "("} }), lexAll<Lexer>("if("));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "ifx"}, {L::open_, "("} }), lexAll<Lexer>("ifx("));
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "if"} }), lexAll<Lexer>("if"));
}

// Only r has a fixed length: the lexeme is the first characters of the match, at the end of the input too.
TEST(TrailingContextTest, FixedRBeforeVariableS) {
    using Lexer = NlTrailingLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "a"}, {L::hash_, "#"}, {L::integer_, "123"}, {L::word_, "b"} }), lexAll<Lexer>("a#123b"));
    ASSERT_EQ((Lexemes<Lexer>{ {L::hash_, "#"}, {L::integer_, "12"} }), lexAll<Lexer>("#12"));
    ASSERT_EQ((Lexemes<Lexer>{ {L::marker_, "@@"}, {L::sign_, "="}, {L::sign_, "-"}, {L::sign_, ";"} }), lexAll<Lexer>("@@=-;"));
}

// The lexer reads past r s without a longer match: it comes back to the end of r.
TEST(TrailingContextTest, RollbackReturnsToTheEndOfR) {
    using Lexer = NlTrailingLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::bound_, "1"}, {L::dots_, ".."}, {L::dot_, "."}, {L::integer_, "2"} }), lexAll<Lexer>("1...2"));
    ASSERT_EQ((Lexemes<Lexer>{ {L::bound_, "1"}, {L::dots_, ".."}, {L::dot_, "."} }), lexAll<Lexer>("1..."));
    ASSERT_EQ((Lexemes<Lexer>{ {L::open_range_, "1...!"} }), lexAll<Lexer>("1...!"));
}

// NlTrailingContexts.nl: plain rules of a pushed context. Their action sees the lexeme up to the end of r, and the next
// match of the context starts at s.
TEST(TrailingContextTest, PlainRulesOfPushedContext) {
    checkContexts("{12..}}", { {C::block_, "{12..}}"} }, "bound:{12|dots:{12..|");
    // the first characters of the match, not of the lexeme; the match before ends on a transition ("..") or on the
    // first character of the next one ("cd")
    checkContexts("{..abb}}", { {C::block_, "{..abb}}"} }, "dots:{..|a:{..a|b:{..ab|b:{..abb|");
    checkContexts("{cdabb}}", { {C::block_, "{cdabb}}"} }, "a:{cda|b:{cdab|b:{cdabb|");
    checkContexts("{abab}}", { {C::block_, "{abab}}"} }, "a:{a|b:{ab|a:{aba|b:{abab|");
}

// The pushed context reads s; its failure or its success are the ones of the rule, as usual.
TEST(TrailingContextTest, PushingRulesOfPushedContext) {
    checkContexts("{@@cd>}}", { {C::block_, "{@@cd>}}"} }, "name:{@@cd>|end:{@@cd>|tag:{@@cd>|");
    checkContexts("{c*==~-", { {C::unknown_, "{c*=="} , {C::unknown_, "~"}, {C::dashes_, "-"} }, "equal:{c*=|equals:{c*=|");
    checkContexts("{c*=abb}}", { {C::block_, "{c*=abb}}"} }, "equal:{c*=|equals:{c*=|a:{c*=a|b:{c*=ab|b:{c*=abb|");
}

// s is given back before the pop: the lexeme of the pushing rule ends before it.
TEST(TrailingContextTest, PopRules) {
    checkContexts("{c};x", { {C::block_, "{c}"}, {C::semicolon_, ";"}, {C::word_, "x"} }, "close:{c}|");
    checkContexts("{c~--x", { {C::block_, "{c~"}, {C::dashes_, "--"}, {C::word_, "x"} }, "tilde:{c~|");
    // the match of "~/-+" ends with the input
    checkContexts("{c~--", { {C::block_, "{c~"}, {C::dashes_, "--"} }, "tilde:{c~|");
}

// A pushing rule of the main context: the pushed context reads s.
TEST(TrailingContextTest, PushingRulesOfMainContext) {
    checkContexts("<<ab>c", { {C::tag_, "<<ab>"}, {C::word_, "c"} }, "name:<<ab>|end:<<ab>|");
    checkContexts(">==x", { {C::equals_, ">="}, {C::equal_, "="}, {C::word_, "x"} }, "equal:>=|");
    // the match of ">/=+" ends with the input
    checkContexts(">=", { {C::equals_, ">="} }, "equal:>=|");
}

// In "a/(aa)*" the automaton comes back to its initial state inside the match: the beginning of the match stays the same.
TEST(TrailingContextTest, MatchGoingThroughTheInitialState) {
    checkContexts("(aaa?", { {C::odd_, "(a"}, {C::word_, "aa"}, {C::question_, "?"} }, "");
    checkContexts("(aaaaa", { {C::odd_, "(a"}, {C::word_, "aaaa"} }, "");
}

// Once only has rules leaving it, and a failure action: it runs when r is not followed by s, or when the push fails.
TEST(TrailingContextTest, ContextWithFailureAction) {
    checkContexts("[abbx", { {C::once_, "[a"}, {C::word_, "bbx"} }, "once:[a|");
    checkContexts("[a;", { {C::unknown_, "[a;"} }, "fail:[a;|");
    checkContexts("[cdd", { {C::unknown_, "[cd"}, {C::word_, "d"} }, "fail:[cd|");
}

// A documented limit: a pushed context has no rollback. After "1.", the 's' of "[0-9]+/\.\." fails after its first
// character: the context fails, although "1" then "." match. The main context goes back to "1" (see
// RollbackReturnsToTheEndOfR).
TEST(TrailingContextTest, SFailingAfterItsFirstCharacterFailsThePushedContext) {
    checkContexts("{1.c}}", { {C::unknown_, "{1.c"}, {C::unknown_, "}"}, {C::unknown_, "}"} }, "");
    checkContexts("{1c.c}}", { {C::block_, "{1c.c}}"} }, "");    // 's' fails on its first character: no limit
}

// NlTrailingRollback.nl: the pushes of "a/bcd" and "x/yzz+" fail, after "abc" and "xyz" have been accepted, further than
// the end of their r.
TEST(TrailingContextTest, FailedPushRollsBackToALongerLexeme) {
    using Lexer = NlTrailingRollbackLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "abcdxyzz";
    Lexer lexer(text);
    ASSERT_EQ((Lexemes<Lexer>{ {L::abc_, "abc"}, {L::d_, "d"}, {L::xyz_, "xyz"}, {L::z_, "z"} }), lexAll(lexer));
    ASSERT_EQ(0, lexer.getRead());   // the action run by C is undone
}

// Without a shorter lexeme, the failed push is unknown text as usual.
TEST(TrailingContextTest, FailedPushWithoutLexeme) {
    checkContexts("<a?", { {C::unknown_, "<a?"} }, "name:<a?|");
}

// NlTrailingCrlf.nl: with the option lineEnds = CrLf, a "\r\n" counts one character in the lengths and is given back, or
// kept, as a whole.
TEST(TrailingContextTest, CrlfIsGivenBackAsAWhole) {
    using Lexer = NlTrailingCrlfLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ((Lexemes<Lexer>{ {L::last_word_, "ab"}, {L::new_line_, "\r\n"}, {L::word_, "c"} }), lexAll<Lexer>("ab\r\nc", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::last_number_, "12"}, {L::new_line_, "\r\n"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("12\r\n\r\n", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::last_number_, "12"}, {L::new_line_, "\n"}, {L::new_line_, "\r\n"} }), lexAll<Lexer>("12\n\r\n", true));
    ASSERT_EQ((Lexemes<Lexer>{ {L::last_word_, "ab"}, {L::underlined_, "\r\n"}, {L::dashes_, "--"} }), lexAll<Lexer>("ab\r\n--", true));
    // option off: the '\r' is no line end
    ASSERT_EQ((Lexemes<Lexer>{ {L::word_, "ab"}, {L::unknown_, "\r"}, {L::underlined_, "\n"}, {L::dashes_, "-"} }), lexAll<Lexer>("ab\r\n-", false));
}

// Any line end of the option lineEnds is given back whole: LS (3 bytes in UTF-8), a lone '\r'.
TEST(TrailingContextTest, LineEndsOfTheMaskAreGivenBackWhole) {
    using Lexer = NlTrailingCrlfLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "ab\xE2\x80\xA8" "12\r\xE2\x80\xA9" "cd\r--";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::Uts18});
    ASSERT_EQ((Lexemes<Lexer>{ {L::last_word_, "ab"}, {L::new_line_, "\xE2\x80\xA8"}, {L::last_number_, "12"}, {L::new_line_, "\r"}, {L::new_line_, "\xE2\x80\xA9"},
                               {L::last_word_, "cd"}, {L::underlined_, "\r"}, {L::dashes_, "--"} }), lexAll(lexer));
}

TEST(TrailingContextTest, CrlfIsGivenBackAsAWholeInPushedContext) {
    using Lexer = NlTrailingCrlfLexer<std::string>;
    using L = Lexer::Lexeme;
    const std::string text = "{ab\r\n\r\nx\r\n}\r\n";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
    ASSERT_EQ((Lexemes<Lexer>{ {L::block_, "{ab\r\n\r\nx\r\n}"}, {L::new_line_, "\r\n"} }), lexAll(lexer));
    ASSERT_EQ(3 + 8, lexer.getWords());     // "{ab" and "{ab\r\n\r\nx"
    ASSERT_EQ(102, lexer.getLines());       // the first and the third alone, the second followed by "x", itself read again
}
