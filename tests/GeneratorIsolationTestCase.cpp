// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include "../include/NanoLexer.h"

using namespace NanoLexer;

// A generator's DFA depends only on its own rules and macros, whatever other generators exist or existed.

TEST(GeneratorIsolationTest, SameLexerNameSameRuleNameBothAlive) {
    LexerGenerator first("lexer");
    first.addExpression("x", "r");
    first.generateLexer();

    LexerGenerator second("lexer");
    second.addExpression("y", "r");
    second.generateLexer();

    ASSERT_EQ("s0:'x'->accept 1;\n", first.getDebugString());
    ASSERT_EQ("s0:'y'->accept 1;\n", second.getDebugString());
}

TEST(GeneratorIsolationTest, SameLexerNameOtherDestroyedFirst) {
    LexerGenerator survivor("lexer");
    survivor.addExpression("x", "r");
    {
        LexerGenerator other("lexer");
        other.addExpression("y", "r");
    }
    survivor.generateLexer();

    ASSERT_EQ("s0:'x'->accept 1;\n", survivor.getDebugString());
}

TEST(GeneratorIsolationTest, SameMacroNameOtherLexerDestroyedFirst) {
    {
        LexerGenerator first("lexA");
        first.addMacro("x", "M");
        first.addExpression("{M}", "r");
        first.generateLexer();
    }
    LexerGenerator second("lexB");
    second.addMacro("y", "M");
    second.addExpression("{M}", "r");
    second.generateLexer();

    ASSERT_EQ("s0:'y'->accept 1;\n", second.getDebugString());
}

TEST(GeneratorIsolationTest, SameMacroNameBothAlive) {
    LexerGenerator first("lexA");
    first.addMacro("x", "M");
    first.addExpression("{M}", "r");
    first.generateLexer();

    LexerGenerator second("lexB");
    second.addMacro("y", "M");
    second.addExpression("{M}", "r");
    second.generateLexer();

    ASSERT_EQ("s0:'x'->accept 1;\n", first.getDebugString());
    ASSERT_EQ("s0:'y'->accept 1;\n", second.getDebugString());
}

TEST(GeneratorIsolationTest, SameMacroNameSameLexerName) {
    LexerGenerator first("lexer");
    first.addMacro("x", "M");
    first.addExpression("{M}", "r");
    first.generateLexer();

    LexerGenerator second("lexer");
    second.addMacro("y", "M");
    second.addExpression("{M}", "r");
    second.generateLexer();

    ASSERT_EQ("s0:'x'->accept 1;\n", first.getDebugString());
    ASSERT_EQ("s0:'y'->accept 1;\n", second.getDebugString());
}

TEST(GeneratorIsolationTest, MacroOfAnotherGeneratorIsUnknown) {
    LexerGenerator first("lexA");
    first.addMacro("x", "M");
    first.addExpression("{M}", "r");
    first.generateLexer();

    LexerGenerator second("lexB", true);
    try
    {
        second.addExpression("{M}", "r");
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "Unknown macro identifier 'M' in expression 'r'" }, e.getMessages());
    }
}

// a rule name is unique only within its context: each rule is built from its own expression
TEST(GeneratorIsolationTest, SameRuleNameInTwoContexts) {
    LexerGenerator generator("lexer");
    generator.addExpression("a", "r");
    generator.addExpression("\"(\"", "open")->setPushContext("ctx");
    generator.newContext("ctx");
    generator.addExpression("b", "r");
    generator.addExpression("\")\"", "close")->setPopAction();
    generator.generateLexer();

    LexerGenerator reference("lexer");
    reference.addExpression("a", "r");
    reference.addExpression("\"(\"", "open")->setPushContext("ctx");
    reference.newContext("ctx");
    reference.addExpression("b", "s");
    reference.addExpression("\")\"", "close")->setPopAction();
    reference.generateLexer();

    ASSERT_EQ(reference.getDebugString(), generator.getDebugString());
    ASSERT_EQ("s0:'('->push ctx accept 2;'a'->accept 1;\ns0:')'->pop;'b'->s0;\n", generator.getDebugString());
}

TEST(GeneratorIsolationTest, GenerateLexerCalledTwice) {
    LexerGenerator generator("lexer");
    generator.addExpression("ab", "r");
    generator.addExpression("a", "s");
    generator.generateLexer();
    auto first = generator.getDebugString();
    try
    {
        generator.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "generateLexer() already called" }, e.getMessages());
    }
    ASSERT_EQ(first, generator.getDebugString());
}

TEST(GeneratorIsolationTest, GenerateLexerCalledTwiceThrowEarly) {
    LexerGenerator generator("lexer", true);
    generator.addExpression("ab", "r");
    generator.addExpression("a", "s");
    generator.generateLexer();
    auto first = generator.getDebugString();
    try
    {
        generator.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "generateLexer() already called" }, e.getMessages());
    }
    ASSERT_EQ(first, generator.getDebugString());
}
