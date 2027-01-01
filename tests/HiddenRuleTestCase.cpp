// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include "../include/NanoLexer.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Hidden rules: a rule never accepted, because rules before it match all its texts, is removed from the automaton of its
// context with a warning. See GLOSSARY.md: Hidden rule.

namespace
{
    using Rules = std::vector<std::pair<std::string, std::string>>;     // expression, name

    struct Generated
    {
        std::string debug;                      // getDebugString()
        std::vector<std::string> warnings;      // "<context>/<rule>: <message>", the context being empty for the main one
        std::vector<std::string> infos;
    };

    Generated generate(const Rules& rules, bool table = false, const std::function<void(LexerGenerator&)>& more = {})
    {
        LexerGenerator generator("test", true);
        generator.setKeywordsTable(table);
        for (const auto& [expression, name] : rules)
            generator.addExpression(expression, name);
        if (more)
            more(generator);
        generator.generateLexer();
        Generated generated{ generator.getDebugString() };
        for (const auto& warning : generator.getWarnings())
            generated.warnings.push_back(warning.contextName + "/" + warning.ruleName + ": " + warning.message);
        for (const auto& info : generator.getInfos())
            generated.infos.push_back(info.message);
        return generated;
    }

    // The warning on a rule hidden by one rule, or by several ("the rules 'a', 'b'").
    std::string hidden(const std::string& rule, const std::string& by, const std::string& context = "")
    {
        return context + "/" + rule + ": rule '" + rule + "' is removed from the automaton: it is never accepted, the rule '" + by + "' before it matches all its texts";
    }

    using Messages = std::vector<std::string>;
}

TEST(HiddenRuleTest, RuleHiddenByOneRule) {
    for (bool table : { false, true })
    {
        auto generated = generate({ { "[a-z]+", "id" }, { "if", "if" } }, table);
        ASSERT_EQ((Messages{ hidden("if", "id") }), generated.warnings);
        ASSERT_EQ(generate({ { "[a-z]+", "id" } }).debug, generated.debug);
        ASSERT_TRUE(generated.infos.empty());
    }
}

// The rules accepted in its place are all named, in order of priority, and only them.
TEST(HiddenRuleTest, RuleHiddenBySeveralRules) {
    ASSERT_EQ((Messages{ "/both: rule 'both' is removed from the automaton: it is never accepted, the rules 'lower', 'upper' before it match all its texts" }),
              generate({ { "[a-z]+", "lower" }, { "[0-9]+", "number" }, { "[A-Z]+", "upper" }, { "if|IF", "both" } }).warnings);
    // a hidden rule hides nothing itself
    ASSERT_EQ((Messages{ hidden("if", "id"), hidden("again", "id") }), generate({ { "[a-z]+", "id" }, { "if", "if" }, { "\"if\"", "again" } }).warnings);
}

// Accepted for a single text, or at a single place: not hidden.
TEST(HiddenRuleTest, RuleAcceptedSomewhereIsKept) {
    const std::vector<Rules> cases = {
        { { "[a-z]+", "lower" }, { "[A-Z]+", "upper" }, { "if|If", "both" } },
        { { "^[a-zA-Z]+", "atStart" }, { "(?i:do)", "do" }, { "\\w+", "word" } },   // in the middle of a line
        { { "[a-zA-Z]+", "id" }, { "(?i:if)$", "atEnd" } },                         // at the end of a line
        { { "[a-z]+", "id" }, { "if\\n", "ifLine" }, { "if$", "atEnd" } },          // at the end of the input only
        { { "if", "if" }, { "if/x", "ifx" } } };                                    // longer match
    for (const auto& rules : cases)
        for (bool table : { false, true })
            ASSERT_EQ(Messages{}, generate(rules, table).warnings) << rules.back().first;
}

TEST(HiddenRuleTest, AnchorsAndTrailingContext) {
    ASSERT_EQ((Messages{ hidden("atStart", "id") }), generate({ { "[a-z]+", "id" }, { "^if", "atStart" } }).warnings);
    ASSERT_EQ((Messages{ hidden("again", "atEnd") }), generate({ { "[a-z]+$", "atEnd" }, { "if$", "again" } }).warnings);
    ASSERT_EQ((Messages{ hidden("ifx", "id") }), generate({ { "[a-z]+", "id" }, { "if/x", "ifx" } }).warnings);
}

// A rule that matches no text, or only the empty one, is hidden by no rule.
TEST(HiddenRuleTest, RuleWithoutTextGetsNoWarning) {
    for (const std::string expression : { "[[a]--[a]]", "\\P{Any}", "[[a]--[a]]*" })
        ASSERT_EQ(Messages{}, generate({ { "[a-z]+", "id" }, { expression, "nothing" } }).warnings) << expression;
    // the empty text is never matched: only the others count
    ASSERT_EQ((Messages{ hidden("star", "id") }), generate({ { "a+", "id" }, { "a*", "star" } }).warnings);
}

// The ids of the rules after a hidden one do not change.
TEST(HiddenRuleTest, IdsAreUnchanged) {
    for (bool table : { false, true })
        ASSERT_EQ("s0:['0'-'9']->s1;['a'-'z']->s2;\ns1:['0'-'9']->s1;else->accept 3;\ns2:['a'-'z']->s2;else->accept 1;\n",
                  generate({ { "[a-z]+", "id" }, { "if", "if" }, { "[0-9]+", "number" } }, table).debug);
}

// A rule of a pushed context is hidden by the rules of its own context only.
TEST(HiddenRuleTest, PushedContext) {
    auto withContext = [](bool withHiddenRule) {
        return [withHiddenRule](LexerGenerator& generator) {
            generator.addExpression("\\(", "open")->setPushContext("Ctx");
            generator.newContext("Ctx");
            generator.addExpression("[a-z]+", "word");
            if (withHiddenRule)
                generator.addExpression("if", "if");
            generator.addExpression("\\)", "close")->setPopAction();
        };
    };
    auto generated = generate({ { "if", "if" } }, false, withContext(true));
    ASSERT_EQ((Messages{ hidden("if", "word", "Ctx") }), generated.warnings);
    ASSERT_EQ(Messages{}, generate({ { "if", "if" } }, false, withContext(false)).warnings);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Before the keywords are folded

// A hidden rule is neither the host rule of a keyword nor an obstacle to its folding.
TEST(HiddenRuleTest, HiddenRuleDoesNotPreventFolding) {
    auto generated = generate({ { "(?i:if)", "anyIf" }, { "if", "exactIf" }, { "[a-zA-Z]+", "id" } }, true);
    ASSERT_EQ("s0:{['A'-'Z'],['a'-'z']}->s1;\ns1:{['A'-'Z'],['a'-'z']}->s1;else->accept 3;\nkeywords(3):(?i:if)->1;\n", generated.debug);
    ASSERT_EQ((Messages{ hidden("exactIf", "anyIf") }), generated.warnings);
    ASSERT_TRUE(generated.infos.empty());
}

// The same keyword twice: the first one is folded into the identifier rule.
TEST(HiddenRuleTest, SameKeywordTwice) {
    auto exact = generate({ { "if", "if" }, { "\"if\"", "again" }, { "[a-z]+", "id" } }, true);
    ASSERT_EQ("s0:['a'-'z']->s1;\ns1:['a'-'z']->s1;else->accept 3;\nkeywords(3):if->1;\n", exact.debug);
    ASSERT_EQ((Messages{ hidden("again", "if") }), exact.warnings);
    ASSERT_TRUE(exact.infos.empty());
}

// (?i:do) after ^[a-zA-Z]+ is accepted in the middle of a line: it stays in the automaton, silently.
TEST(HiddenRuleTest, KeywordAfterAnAnchoredRuleStaysSilently) {
    const Rules rules{ { "^[a-zA-Z]+", "atStart" }, { "(?i:do)", "do" }, { "\\w+", "word" } };
    auto generated = generate(rules, true);
    ASSERT_EQ(generate(rules).debug, generated.debug);
    ASSERT_NE(std::string::npos, generated.debug.find("accept 2"));
    ASSERT_TRUE(generated.warnings.empty());
    ASSERT_TRUE(generated.infos.empty());
}
