// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlSetOperationsLexer.h>
#include "LexerFixture.h"
#include "checkLexemes.h"
#include "DescriptionReader.h"
#include "../include/NanoLexer.h"

using namespace NanoLexer;

// Set operations inside brackets: nested classes, difference '--' and intersection '&&'.

namespace
{
    // Each expression and an equivalent one without nested class nor operator.
    using Equivalences = std::vector<std::pair<std::string, std::string>>;

    class SetOperationTest : public LexerFixture
    {
    protected:
        void expectEquivalent(const Equivalences& equivalences)
        {
            for (const auto& [expression, expected] : equivalences)
                EXPECT_EQ(generateDebugStr({ expected }), generateDebugStr({ expression })) << expression;
        }
    };

    std::vector<std::string> errorsOf(const std::string& expression)
    {
        LexerGenerator generator("test", true);
        try
        {
            generator.addExpression(expression, "e");
        }
        catch (const NanoLexerException& e)
        {
            return e.getMessages();
        }
        return {};
    }

    std::vector<std::string> error(const std::string& message, int row)
    {
        return { message + " at row " + std::to_string(row) + " in expression 'e'" };
    }

    std::string leftOperandError(const std::string& op)
    {
        return "Character or interval in the left operand of '" + op + "' (put the operand between brackets: [[...]" + op + "[...]])";
    }

    std::string rightOperandError(const std::string& op)
    {
        return "Character or interval as the right operand of '" + op + "' (put the operand between brackets: [[...]" + op + "[...]])";
    }

    const std::string unionAfterOperandError = "Operator expected after the right operand of '--' or '&&' (put a union between brackets)";
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Sets

TEST_F(SetOperationTest, Nesting) {
    expectEquivalent({
            { "[:alpha:]", "[a-zA-Z]" }, { "[[a-z]]", "[a-z]" }, { "[[a-z][0-9]_]", "[a-z0-9_]" }, { "[_[a-z]0-9]", "[a-z0-9_]" }, { "[a[^b]]", "[^b]" },
            { "[[[a]b[c[d]]]]", "[a-d]" }, { "[^[a-z]]", "[^a-z]" }, { "[^[^a-z]]", "[a-z]" }, { "[[:alpha:][:;]]", "[a-zA-Z:;]" } });
}

TEST_F(SetOperationTest, Difference) {
    expectEquivalent({
            { "[[a-z]--[aeiou]]", "[b-df-hj-np-tv-z]" }, { "[\\w--[_]]", "[0-9A-Za-z]" }, { "[\\w--\\d]", "[A-Z_a-z]" },
            { "[[:alnum:]--[:alpha:]]", "[0-9]" }, { "[\\W--[^!-/]]", "[!-\\/]" }, { "[\\p{ASCII}--\\P{Nd}]", "[0-9]" },
            { "[[a-c]--[x-z]]", "[a-c]" } });
}

TEST_F(SetOperationTest, Intersection) {
    expectEquivalent({
            { "[[a-m]&&[g-z]]", "[g-m]" }, { "[\\w&&\\d]", "[0-9]" }, { "[\\p{ID_Continue}&&\\p{ASCII}]", "[0-9A-Z_a-z]" },
            { "[\\W&&[^\\n]]", "[^\\w\\n]" }, { "[[:xdigit:]&&[:lower:]]", "[a-f]" } });
}

// The same precedence, from left to right; the left operand may be a union of classes; '^' applies to the whole.
TEST_F(SetOperationTest, Chains) {
    expectEquivalent({
            { "[[a-z]--[a-c]--[x-z]]", "[d-w]" },
            { "[[a-z]--[a-m]&&[k-p]]", "[n-p]" },
            { "[[a-z]&&[a-m]--[c-z]]", "[a-b]" },
            { "[[a-z]--[[a-m]&&[k-p]]]", "[a-jn-z]" },
            { "[[a-c][x-z]\\d--[by5]]", "[acxz0-46-9]" },
            { "[[[a-f]--[c]]g]", "[abd-g]" },
            { "[^[a-z]--[aeiou]]", "[^b-df-hj-np-tv-z]" },
            { "[[^a-z]&&[^A-Z]]", "[^a-zA-Z]" } });
}

// U+0391 is Greek, U+0410 Cyrillic
TEST_F(SetOperationTest, OnProperties) {
    expectEquivalent({
            { "[\\p{L}--\\p{sc=Greek}]", "[^\\P{L}\\p{sc=Greek}]" },
            { "[[\\p{L}--\\p{sc=Greek}]&&[a\\u{391}\\u{410}1]]", "[a\\u{410}]" },
            { "[\\p{White_Space}--[\\u{80}-\\u{10FFFF}]]", "[\\t-\\r ]" } });
}

TEST_F(SetOperationTest, EmptyAndWholeResults) {
    for (const auto* expression : { "[[a]--[a]]", "[[a]&&[b]]", "[\\p{Any}--\\p{Any}]", "[^[a]--[a]]" })
    {
        const bool whole = expression[1] == '^';
        EXPECT_EQ(generateDebugStr({ whole ? "\\p{Any}" : "\\P{Any}" }), generateDebugStr({ expression })) << expression;
        EXPECT_EQ(generateDebugStr({ whole ? "a|\\p{Any}" : "a" }), generateDebugStr({ std::string("a|") + expression })) << expression;
    }
}

// Escaped, alone, outside brackets or between quotes, '-' and '&' are not operators.
TEST_F(SetOperationTest, LiteralCharacters) {
    expectEquivalent({
            { "[\\&\\&]", "&" }, { "[a&b]", "[ab\\&]" }, { "[&]", "&" }, { "[\\--x]", "[\\x2d-x]" }, { "[!-\\-]", "[!-\\x2d]" },
            { "\"--\"", "\\-\\-" }, { "\"&&\"", "\\&\\&" }, { "&&", "\\&\\&" }, { "[[a]\\-\\-[b]]", "[ab\\-]" }, { "[\\[a\\]]", "[\\x5ba\\x5d]" } });
}

// After a nested class, the brackets are still open: '"' is an ordinary character. After the last ']', it opens a string.
TEST_F(SetOperationTest, Quotes) {
    EXPECT_EQ(generateDebugStr({ "[a\\\"]" }), generateDebugStr({ "[[a]\"]" }));
    EXPECT_EQ(generateDebugStr({ "a\\]" }), generateDebugStr({ "[[a]]\"]\"" }));
}

TEST_F(SetOperationTest, InPushedContext) {
    ASSERT_EQ(generateDebugStrMultiContext({ { "a" }, { "[acd]+", "b" } }, { {}, { 2 } }),
              generateDebugStrMultiContext({ { "a" }, { "[[a-d]--[b]]+", "b" } }, { {}, { 2 } }));
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Errors

TEST(SetOperationErrorTest, CharacterOrIntervalAsOperand) {
    EXPECT_EQ(error(leftOperandError("--"), 5), errorsOf("[a-z--aeiou]"));
    EXPECT_EQ(error(leftOperandError("--"), 5), errorsOf("[a-z--[aeiou]]"));
    EXPECT_EQ(error(leftOperandError("&&"), 5), errorsOf("[a-z&&b]"));
    EXPECT_EQ(error(leftOperandError("--"), 4), errorsOf("[\\p{L}_--\\p{Lu}]"));
    EXPECT_EQ(error(leftOperandError("--"), 4), errorsOf("[_\\p{L}--\\p{Lu}]"));
    EXPECT_EQ(error(rightOperandError("--"), 5), errorsOf("[\\w--_]"));
    EXPECT_EQ(error(rightOperandError("&&"), 5), errorsOf("[\\w&&a-z]"));
    EXPECT_EQ(error(rightOperandError("&&"), 5), errorsOf("[\\w&&&]"));
    EXPECT_EQ(error(rightOperandError("&&"), 8), errorsOf("[\\w--\\d&&a]"));
}

TEST(SetOperationErrorTest, ElementAfterRightOperand) {
    EXPECT_EQ(error(unionAfterOperandError, 6), errorsOf("[\\p{L}--\\p{Lu}\\p{Nd}]"));
    EXPECT_EQ(error(unionAfterOperandError, 6), errorsOf("[\\w--\\d_]"));
    EXPECT_EQ(error(unionAfterOperandError, 6), errorsOf("[\\w--\\d[_]]"));
}

TEST(SetOperationErrorTest, MissingOperand) {
    const std::string message = "Operand expected before '";
    EXPECT_EQ(error(message + "&&' (write '\\&' for the character)", 2), errorsOf("[&&]"));
    EXPECT_EQ(error(message + "--' (write '\\-' for the character)", 2), errorsOf("[--[a]]"));
    EXPECT_EQ(error(message + "--' (write '\\-' for the character)", 3), errorsOf("[^--[a]]"));
    EXPECT_EQ(error("syntax error", 7), errorsOf("[[a]--]"));
    EXPECT_EQ(error("syntax error", 7), errorsOf("[[a]&&&&[b]]"));
    EXPECT_EQ(error("syntax error", 3), errorsOf("[[]]"));
}

// A misspelled POSIX class is not read as a nested class.
TEST(SetOperationErrorTest, UnknownPosixClass) {
    EXPECT_EQ(error("Unknown POSIX class '[:alhpa:]'", 2), errorsOf("[[:alhpa:]]"));
    EXPECT_EQ(error("Unknown POSIX class '[:^alpha:]'", 4), errorsOf("a[b[:^alpha:]c]"));
}

// The scanner starts each parse outside brackets.
TEST(SetOperationErrorTest, UnclosedNestedClass) {
    for (const std::string expression : { "[[a", "[[a]", "[[a]--[b]", "[[[a]--b" })
    {
        EXPECT_EQ(1u, errorsOf(expression).size()) << expression;
        EXPECT_TRUE(errorsOf("[a]\"]\"[[b]--[c]]").empty()) << expression;
    }
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Descriptions

// The pattern ends at the first blank outside every bracket.
TEST(SetOperationDescriptionTest, MatchesHandBuiltGenerator) {
    LexerGenerator handBuilt("test");
    handBuilt.addMacro("[b-df-hj-np-tv-z]", "C");
    handBuilt.addExpression("{C}+", "a");
    handBuilt.addExpression("[0-9 ]", "b");
    handBuilt.addExpression("[A\\\" ]", "c");
    handBuilt.addExpression("[:]", "d");
    handBuilt.addExpression("[: ]x", "e");
    handBuilt.generateLexer();

    auto description = readDescription(
        "C [[a-z]--[aeiou]]\n%%\n{C}+ %name a\n[[[0-9]--[x]] ] %name b\n[[A]\" ] %name c\n[[:;]--[;]] %name d\n[[[:;]--[;]] ]x %name e\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    description.generator->generateLexer();
    ASSERT_EQ(handBuilt.getDebugString(), description.generator->getDebugString());
}

TEST(SetOperationDescriptionTest, ErrorsAtTheLineOfTheirRule) {
    ASSERT_EQ((std::vector<std::string>{
            "test.nl(3): " + rightOperandError("--") + " at row 5",
            "test.nl(5): syntax error at row 7",
            "test.nl(6): " + unionAfterOperandError + " at row 12" }),
        readDescription("%%\n[\\w--[_]] %name a\n[\\w--_] %name b\n[[a]--[ ]] %name c\n[[b]--] %name d\n[[a-z]--[x] ] %name e\n", "test.nl").errors);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Generated lexer

TEST(SetOperationLexerTest, Lexemes) {
    using Lexer = NlSetOperationsLexer<std::string>;
    using L = Lexer::Lexeme;
    // U+00E9 is a letter out of ASCII, U+0663 a digit out of ASCII
    checkLexemes<Lexer, L>("strength a12\n\xC3\xA9t\xD9\xA3" "4", {
        {L::consonants_, "str"}, {L::vowels_, "e"}, {L::consonants_, "ngth"}, {L::blank_, " "}, {L::vowels_, "a"}, {L::digits_, "12"},
        {L::blank_, "\n"}, {L::letters_, "\xC3\xA9"}, {L::consonants_, "t"}, {L::unknown_, "\xD9\xA3"}, {L::digits_, "4"} });
}
