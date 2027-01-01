// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include "LexerFixture.h"
#include "checkLexemes.h"
#include "DescriptionReader.h"
#include "../include/NanoLexer.h"
#include <functional>
#include <NlCaseInsensitiveLexer.h>

using namespace NanoLexer;

// The case-insensitive group (?i:r).

namespace
{
    // Each expression and an equivalent one without group.
    using Equivalences = std::vector<std::pair<std::string, std::string>>;

    class CaseInsensitiveTest : public LexerFixture
    {
    protected:
        void expectEquivalent(const Equivalences& equivalences)
        {
            for (const auto& [expression, expected] : equivalences)
                EXPECT_EQ(generateDebugStr({ expected }), generateDebugStr({ expression })) << expression;
        }
    };
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Sets

TEST_F(CaseInsensitiveTest, Keyword) {
    ASSERT_EQ("s0:{'I','i'}->s1;\ns1:{'F','f'}->accept 1;\n", generateDebugStr({ "(?i:if)" }));
}

TEST_F(CaseInsensitiveTest, OnlyTheInsideOfTheGroup) {
    expectEquivalent({
            { "a(?i:b)c", "a[bB]c" }, { "(?i:a)b", "[aA]b" }, { "(?i:a|bc)d", "([aA]|[bB][cC])d" }, { "(?i:a)[b]", "[aA]b" },
            { "(?i:a(?i:b)c)d", "[aA][bB][cC]d" }, { "(a(?i:(b)c))d", "a[bB][cC]d" }, { "(?i:a)(?i:b)c", "[aA][bB]c" } });
}

TEST_F(CaseInsensitiveTest, PostfixOperators) {
    expectEquivalent({
            { "(?i:ab)+", "([aA][bB])+" }, { "x(?i:ab)?", "x([aA][bB])?" }, { "x(?i:a)*", "x[aA]*" }, { "(?i:a{2,3}b)", "[aA]{2,3}[bB]" },
            { "(?i:a){2}", "[aA]{2}" }, { "(?i:ab+)", "[aA][bB]+" } });
}

// However a character is written.
TEST_F(CaseInsensitiveTest, Characters) {
    expectEquivalent({
            { "(?i:\"end-if\")", "[eE][nN][dD]\\-[iI][fF]" }, { "(?i:\\x61\\u{62}\\x{43})", "[aA][bB][cC]" },
            { "(?i:\\n\\t1\\*)", "\\n\\t1\\*" }, { "(?i:.)", "." }, { "(?i:\xC3\xA9)", "[\\u{E9}\\u{C9}]" } });
}

// The characters and the intervals are closed under case, not the predefined classes nor the Unicode property classes.
TEST_F(CaseInsensitiveTest, Classes) {
    expectEquivalent({
            { "(?i:[a-e])", "[a-eA-E]" }, { "(?i:[aX-Z1])", "[aAx-zX-Z1]" }, { "(?i:[[:lower:]])", "[a-z]" }, { "(?i:[:upper:])", "[A-Z]" },
            { "(?i:\\p{Lu})", "\\p{Lu}" }, { "(?i:\\P{Lu})", "\\P{Lu}" }, { "(?i:[a-c\\p{Nd}])", "[a-cA-C\\p{Nd}]" }, { "(?i:[a[:upper:]])", "[aA-Z]" } });
}

// The closure applies before the complements and the set operations.
TEST_F(CaseInsensitiveTest, ComplementsAndSetOperations) {
    expectEquivalent({
            { "(?i:[^a])", "[^aA]" }, { "(?i:[^a-c\\n])", "[^a-cA-C\\n]" }, { "(?i:[[a-z]--[aeiou]])", "[[a-zA-Z]--[aeiouAEIOU]]" },
            { "(?i:[\\p{Lu}&&[a-c]])", "[A-C]" }, { "(?i:[\\w--[^x]])", "[xX]" }, { "(?i:[^[a-z]--[a]])", "[^b-zB-Z]" } });
}

// The same simple case folding, but never between an ASCII and a non-ASCII character.
TEST_F(CaseInsensitiveTest, Equivalence) {
    expectEquivalent({
            { "(?i:k)", "[kK]" }, { "(?i:K)", "[kK]" }, { "(?i:\\u{212A})", "\\u{212A}" }, { "(?i:s)", "[sS]" }, { "(?i:\\u{17F})", "\\u{17F}" },
            { "(?i:i)", "[iI]" }, { "(?i:\\u{130})", "\\u{130}" }, { "(?i:\\u{131})", "\\u{131}" },
            { "(?i:\\u{3C3})", "[\\u{3A3}\\u{3C2}\\u{3C3}]" }, { "(?i:\\u{3C2})", "[\\u{3A3}\\u{3C2}\\u{3C3}]" }, { "(?i:\\u{3A3})", "[\\u{3A3}\\u{3C2}\\u{3C3}]" },
            { "(?i:\\u{DF})", "[\\u{DF}\\u{1E9E}\\u{1DF95}]" }, { "(?i:\\u{1E9E})", "[\\u{DF}\\u{1E9E}\\u{1DF95}]" },
            { "(?i:\\u{10400})", "[\\u{10400}\\u{10428}]" },
            // across the ASCII limit: 'Z', the lower case of U+00C0-U+00DE, and the equivalents of U+00B5, U+00C5 and U+00DF
            { "(?i:[z-\\u{E0}])", "[Zz-\\u{F6}\\u{F8}-\\u{FE}\\u{39C}\\u{3BC}\\u{212B}\\u{1E9E}\\u{1DF95}]" } });
}

TEST_F(CaseInsensitiveTest, WholeRange) {
    expectEquivalent({ { "(?i:[\\u{0}-\\u{10FFFF}])", "\\p{Any}" } });
}

TEST_F(CaseInsensitiveTest, AnchorsAndTrailingContextOutsideTheGroup) {
    expectEquivalent({
            { "^(?i:rem)", "^[rR][eE][mM]" }, { "(?i:end)$", "[eE][nN][dD]$" }, { "(?i:a)/(?i:b)", "[aA]/[bB]" }, { "a/(?i:b)", "a/[bB]" } });
}

// Between quotes, or with an escaped parenthesis, there is no group.
TEST_F(CaseInsensitiveTest, NotAGroup) {
    expectEquivalent({ { "\"(?i:\"a", "\\(\\?i:a" }, { "\\(?i:a", "(\\()?i:a" } });
}

TEST_F(CaseInsensitiveTest, InPushedContext) {
    ASSERT_EQ(generateDebugStrMultiContext({ { "a" }, { "[eE][nN][dD]", "b" } }, { {}, { 1 } }),
              generateDebugStrMultiContext({ { "a" }, { "(?i:end)", "b" } }, { {}, { 1 } }));
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Macros

namespace
{
    // The debug string of a lexer with macros {name, expression} and unnamed rules.
    std::string debugOf(const std::vector<std::pair<std::string, std::string>>& macros, const std::vector<std::string>& rules)
    {
        LexerGenerator generator("test", true);
        for (const auto& [name, expression] : macros)
            generator.addMacro(expression, name);
        for (const auto& rule : rules)
            generator.addExpression(rule);
        generator.generateLexer();
        return generator.getDebugString();
    }
}

// The same macro is case-sensitive outside a group.
TEST(CaseInsensitiveMacroTest, InsideAndOutsideAGroup) {
    EXPECT_EQ(debugOf({}, { "1if", "2[iI][fF]", "3[iI][fF]if" }), debugOf({ { "KW", "if" } }, { "1{KW}", "2(?i:{KW})", "3(?i:{KW}){KW}" }));
    EXPECT_EQ(debugOf({}, { "[^aA]", "1[^a]" }), debugOf({ { "C", "[^a]" } }, { "(?i:{C})", "1{C}" }));
}

TEST(CaseInsensitiveMacroTest, MacroOfAMacro) {
    const std::vector<std::pair<std::string, std::string>> macros{ { "A", "a" }, { "B", "{A}b" } };
    EXPECT_EQ(debugOf({}, { "1ab", "2[aA][bB]" }), debugOf(macros, { "1{B}", "2(?i:{B})" }));
}

TEST(CaseInsensitiveMacroTest, GroupInAMacro) {
    const std::vector<std::pair<std::string, std::string>> macros{ { "A", "a(?i:b)" }, { "B", "(?i:{A})c" } };
    EXPECT_EQ(debugOf({}, { "1a[bB]", "2[aA][bB]c" }), debugOf(macros, { "1{A}", "2{B}" }));
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Generated names

// The name of an unnamed rule of the main context.
static std::string nameOf(const std::string& expression)
{
    LexerGenerator generator("test", true);
    return generator.addExpression(expression)->getName();
}

TEST(CaseInsensitiveNameTest, LettersOfTheGroupAsWritten) {
    EXPECT_EQ("select", nameOf("(?i:select)"));
    EXPECT_EQ("SELECT", nameOf("(?i:SELECT)"));
    EXPECT_EQ("Select", nameOf("(?i:Select)"));
    for (const auto* expression : { "(?i:end\\-if)", "(?i:\"select\")", "(?i:end)if", "(?i:a1)", "(?i:a)(?i:b)", "(?i:(a))", "(select)" })
        EXPECT_EQ("_lexeme_1", nameOf(expression)) << expression;
}

TEST(CaseInsensitiveNameTest, Conflicts) {
    LexerGenerator generator("test", true);
    generator.addExpression("select");
    EXPECT_THROW(generator.addExpression("(?i:select)"), NanoLexerException);
    EXPECT_NO_THROW(generator.addExpression("(?i:SELECT)"));
    EXPECT_THROW(generator.addExpression("(?i:eof)"), NanoLexerException);
    EXPECT_NO_THROW(generator.addExpression("(?i:eof)", "end"));
}

TEST(CaseInsensitiveNameTest, InADescription) {
    LexerGenerator handBuilt("test");
    handBuilt.addExpression("[sS][eE][lL][eE][cC][tT]", "select");
    handBuilt.addExpression("[iI][fF]", "kwIf");
    handBuilt.addExpression("[eE][nN][dD] [iI][fF]", "endIf");
    handBuilt.generateLexer();

    auto description = readDescription("KW if\n%%\n(?i:select)\n(?i:{KW}) %name kwIf\n(?i:\"end if\") %name endIf\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    description.generator->generateLexer();
    EXPECT_EQ(handBuilt.getDebugString(), description.generator->getDebugString());

    EXPECT_EQ((std::vector<std::string>{ "test.nl(3): duplicate lexeme name 'select', already used at line 2" }),
        readDescription("%%\nselect\n(?i:select)\n", "test.nl").errors);
    EXPECT_EQ((std::vector<std::string>{ "test.nl(2): Generated lexeme name 'eof' conflicts with the predefined lexeme 'eof_', give the expression a name" }),
        readDescription("%%\n(?i:eof)\n", "test.nl").errors);

    auto names = readDescription("%%\n(?i:select)\n(?i:SELECT)\n(?i:\"select\")\n(?i:end)if\n(?i:end\\-if)\n(?i:from) %name kwFrom\n", "test.nl");
    ASSERT_TRUE(names.errors.empty()) << names.errors.front();
    for (const auto* name : { "select", "SELECT", "_lexeme_3", "_lexeme_4", "_lexeme_5", "kwFrom" })
        EXPECT_NE(nullptr, names.generator->getExpression(name)) << name;
    EXPECT_EQ((std::vector<std::string>{ "test.nl(3): syntax error at row 2" }), readDescription("%%\na\n(?i)b %name b\n", "test.nl").errors);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Errors

namespace
{
    std::vector<std::string> errorsOf(const std::function<void(LexerGenerator&)>& build)
    {
        LexerGenerator generator("test");
        build(generator);
        try
        {
            generator.generateLexer();
        }
        catch (const NanoLexerException& e)
        {
            return e.getMessages();
        }
        return {};
    }
}

// The expression added next is case-sensitive, and read without error.
TEST(CaseInsensitiveErrorTest, SyntaxErrors) {
    const std::vector<std::pair<std::string, int>> errors{
        { "(?i:)", 5 }, { "(?i:ab", 6 }, { "(?i:[a", 6 }, { "(?i)", 2 }, { "(?i)a", 2 }, { "(?-i:a)", 2 }, { "(?:a)", 2 }, { "(?I:a)", 2 },
        { "(?i:^a)", 5 }, { "(?i:a/b)", 6 }, { "a(?i:", 2 }, { "[(?i:]", 2 } };
    for (const auto& [expression, row] : errors)
    {
        const std::vector<std::string> expected{ "syntax error at row " + std::to_string(row) + " in expression 'e'" };
        EXPECT_EQ(expected, errorsOf([&](LexerGenerator& generator) { generator.addExpression(expression, "e"); })) << expression;

        LexerGenerator next("test");
        next.addExpression("ab", "next");
        next.generateLexer();
        EXPECT_EQ("s0:'a'->s1;\ns1:'b'->accept 1;\n", next.getDebugString()) << expression;
    }
}

// A macro is parsed twice, its error is reported once.
TEST(CaseInsensitiveErrorTest, MacroErrorsAreReportedOnce) {
    EXPECT_EQ((std::vector<std::string>{ "syntax error at row 2 in macro 'M'" }), errorsOf([](LexerGenerator& generator) {
        generator.addMacro("a)", "M");
        generator.addExpression("(?i:{M})b", "e");
    }));
    EXPECT_EQ((std::vector<std::string>{ "Unknown macro identifier 'X' in macro 'M'" }), errorsOf([](LexerGenerator& generator) {
        generator.addMacro("{X}", "M");
        generator.addExpression("{M}b", "e");
    }));
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Generated lexer

TEST(CaseInsensitiveLexerTest, Lexemes) {
    using Lexer = NlCaseInsensitiveLexer<std::string>;
    using L = Lexer::Lexeme;
    // U+00E9 and U+00C9; U+017F is not an 's', U+212A not a 'k'
    checkLexemes<Lexer, L>("select SELECT sElEcT selects As as From END-if \xC3\xA9t\xC3\xA9 \xC3\x89T\xC3\xA9 \xC5\xBF" "elect", {
        {L::select_, "select"}, {L::select_, "SELECT"}, {L::select_, "sElEcT"}, {L::id_, "selects"}, {L::id_, "As"}, {L::as_, "as"}, {L::from_, "From"},
        {L::endIf_, "END-if"}, {L::summer_, "\xC3\xA9t\xC3\xA9"}, {L::summer_, "\xC3\x89T\xC3\xA9"}, {L::id_, "\xC5\xBF" "elect"} });
}
