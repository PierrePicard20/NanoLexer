// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlPopRuleLexer.h>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Pop rules whose match may go on, such as "[a-z]+ %pop". The lexer knows that the match is complete only once it has
// read the next character: this character is not part of the match and must be read again after the pop.
// The lexer is described in nl/NlPopRule.nl.

namespace
{
    using Lexer = NlPopRuleLexer<std::string>;
    using L = Lexer::Lexeme;
    using Lexemes = std::vector<std::pair<L, std::string>>;

    // Lexes to the end of the input; returns each lexeme with its match string.
    Lexemes lexAll(Lexer& lexer)
    {
        Lexemes lexemes;
        for (auto lex = lexer.lex(); lex != L::eof_; lex = lexer.lex())
            lexemes.emplace_back(lex, lexer.getMatchString());
        return lexemes;
    }

    Lexemes lexAll(const std::string& text)
    {
        Lexer lexer(text);
        return lexAll(lexer);
    }
}

TEST(PopRuleTest, CharacterAfterThePopStartsTheNextLexeme) {
    EXPECT_EQ((Lexemes{ {L::variable_, "$user"}, {L::semicolon_, ";"} }), lexAll("$user;"));
    EXPECT_EQ((Lexemes{ {L::variable_, "$user"}, {L::number_, "42"} }), lexAll("$user42"));
}

// The '"' that ends "$user" is read again by String, the context that pushed Variable: it closes the string.
TEST(PopRuleTest, CharacterAfterThePopIsReadByThePushingContext) {
    EXPECT_EQ((Lexemes{ {L::string_, R"("Hello $user")"}, {L::semicolon_, ";"} }), lexAll(R"("Hello $user";)"));
}

TEST(PopRuleTest, ActionSeesTheLexemeUpToTheEndOfTheMatch) {
    const std::string text = "$user;";
    Lexer lexer(text);
    lexer.lex();
    EXPECT_EQ("$user", lexer.getSeenByPop());
}

// With the option lineEnds = CrLf, "\r\n" is one character: both of its positions are given back.
TEST(PopRuleTest, CrlfAfterThePopIsGivenBackWhole) {
    const std::string text = "$user\r\n";
    Lexer lexer(text, {.lineEnds = Lexer::LineEnds::CrLf});
    EXPECT_EQ((Lexemes{ {L::variable_, "$user"}, {L::new_line_, "\r\n"} }), lexAll(lexer));
    EXPECT_EQ("$user", lexer.getSeenByPop());
}

// The context Block has a rule with the anchor '^': here, the pop rule itself.
TEST(PopRuleTest, CharacterIsGivenBackInAContextWithALineStartRule) {
    const std::string text = "<<<\na=b\n===;";
    Lexer lexer(text);
    EXPECT_EQ((Lexemes{ {L::block_, "<<<\na=b\n==="}, {L::semicolon_, ";"} }), lexAll(lexer));
    EXPECT_EQ("<<<\na=b\n===", lexer.getSeenByPop());
}

// The context Code has a rule r/s where only r has a fixed length: "0/[0-9]+" matches each leading zero,
// then the pop rule matches "42" and gives ";" back.
TEST(PopRuleTest, CharacterIsGivenBackInAContextWithATrailingContext) {
    EXPECT_EQ((Lexemes{ {L::code_, "#0042"}, {L::semicolon_, ";"} }), lexAll("#0042;"));
}

// Nothing follows the match: it is complete all the same.
TEST(PopRuleTest, MatchEndedByTheEndOfTheInput) {
    const std::string text = "$user";
    Lexer lexer(text);
    EXPECT_EQ((Lexemes{ {L::variable_, "$user"} }), lexAll(lexer));
    EXPECT_EQ("$user", lexer.getSeenByPop());
}

// The variable is complete, but nothing closes the string.
TEST(PopRuleTest, EndOfInputStillFailsAnUnclosedContext) {
    const std::string text = R"("Hello $user)";
    Lexer lexer(text);
    EXPECT_EQ((Lexemes{ {L::unknown_, text} }), lexAll(lexer));
    EXPECT_EQ(text, lexer.getSeenByPop());
}
