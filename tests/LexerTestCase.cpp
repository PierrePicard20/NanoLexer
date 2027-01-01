// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include "LexerFixture.h"
#include "../include/NanoLexer.h"

TEST_F(LexerFixture, Lexer01) {
    strings exprRegs{ "abc", "[a-z]+" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected = 
R"regexp(s0:'a'->s1;['a'-'z']->s2;
s1:'b'->s3;['a'-'z']->s2;else->accept 2;
s2:['a'-'z']->s2;else->accept 2;
s3:'c'->s4;['a'-'z']->s2;else->accept 2;
s4:['a'-'z']->s2;else->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer02) {
    strings exprRegs{ "[0-9]+\\$", "[0-9]+\\x80" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:['0'-'9']->s1;
s1:'$'->accept 1;128->accept 2;['0'-'9']->s1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer03) {
    strings exprRegs{ "[0-9]+\\$", "[0-9]+5" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:['0'-'9']->s1;
s1:'$'->accept 1;'5'->s2;['0'-'9']->s1;
s2:'$'->accept 1;'5'->s2;['0'-'9']->s1;else->accept 2;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer04) {
    strings exprRegs{ "ab", "cd", "[a-z]+" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:'a'->s1;'c'->s3;['a'-'z']->s2;
s1:'b'->s4;['a'-'z']->s2;else->accept 3;
s2:['a'-'z']->s2;else->accept 3;
s3:'d'->s5;['a'-'z']->s2;else->accept 3;
s4:['a'-'z']->s2;else->accept 1;
s5:['a'-'z']->s2;else->accept 2;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer05) {
    strings exprRegs{ "class", "while", "for", "using", "[a-z]+" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:'c'->s2;'f'->s3;'u'->s4;'w'->s5;['a'-'z']->s1;
s1:['a'-'z']->s1;else->accept 5;
s2:'l'->s6;['a'-'z']->s1;else->accept 5;
s3:'o'->s7;['a'-'z']->s1;else->accept 5;
s4:'s'->s8;['a'-'z']->s1;else->accept 5;
s5:'h'->s9;['a'-'z']->s1;else->accept 5;
s6:'a'->s10;['a'-'z']->s1;else->accept 5;
s7:'r'->s11;['a'-'z']->s1;else->accept 5;
s8:'i'->s12;['a'-'z']->s1;else->accept 5;
s9:'i'->s13;['a'-'z']->s1;else->accept 5;
s10:'s'->s14;['a'-'z']->s1;else->accept 5;
s11:['a'-'z']->s1;else->accept 3;
s12:'n'->s15;['a'-'z']->s1;else->accept 5;
s13:'l'->s16;['a'-'z']->s1;else->accept 5;
s14:'s'->s17;['a'-'z']->s1;else->accept 5;
s15:'g'->s18;['a'-'z']->s1;else->accept 5;
s16:'e'->s19;['a'-'z']->s1;else->accept 5;
s17:['a'-'z']->s1;else->accept 1;
s18:['a'-'z']->s1;else->accept 4;
s19:['a'-'z']->s1;else->accept 2;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer06) {
    std::vector<std::set<int>> pop{ {},  { 2 } };
    std::vector<strings> exprRegs{ {}, { "[^\\*]+", "\\*", "\\*\\/" } }; // matches the content of C multiline comment
    auto debugStr{ generateDebugStrMultiContext(exprRegs, pop) };

    auto expected =
R"regexp(s0:'*'->s2;else->s1;
s1:}'*'{->s1;else->s0;
s2:'/'->pop;else->s0;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer07) {
    strings exprRegs{ "ab", "ac" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:'a'->s1;
s1:'b'->accept 1;'c'->accept 2;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer08) {
    strings exprRegs{ "(ab)+", "(ac)+" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:'a'->s1;
s1:'b'->s2;'c'->s3;
s2:'a'->s4;else->accept 1;
s3:'a'->s5;else->accept 2;
s4:'b'->s2;
s5:'c'->s3;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer09) {
    strings exprRegs{ "x+" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:'x'->s1;
s1:'x'->s1;else->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer10) {
    strings exprRegs{ "(ab)|(ac)|([a-z]+)" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:['a'-'z']->s1;
s1:['a'-'z']->s1;else->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer11) {
	strings exprRegs{ "a{3}" };
	auto debugStr{ generateDebugStr(exprRegs) };

	auto expected =
R"regexp(s0:'a'->s1;
s1:'a'->s2;
s2:'a'->accept 1;
)regexp";
	ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer12) {
	strings exprRegs{ "a{2,4}" };
	auto debugStr{ generateDebugStr(exprRegs) };

	auto expected =
R"regexp(s0:'a'->s1;
s1:'a'->s2;
s2:'a'->s3;else->accept 1;
s3:'a'->accept 1;else->accept 1;
)regexp";
	ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer13) {
    strings exprRegs{ "\"(,)\"" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:'('->s1;
s1:','->s2;
s2:')'->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer14) {
    strings exprRegs{ "\"\\\"\"" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:'"'->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

// A pushing rule prints "push <Context>" instead of its target, on a transition into its final state as on the
// fallthrough of its accepting state; in the main context it also prints the accepted rule.
TEST(LexerDebugString, PushingRulesPrintTheirPushedContext) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression(R"(\<+)")->setPushContext("Tag");
    generator.addExpression(R"(\[)")->setPushContext("Tag");
    generator.newContext("Tag");
    generator.addExpression("@+")->setPushContext("Name");
    generator.addExpression(R"(\>)")->setPopAction();
    generator.addExpression(R"(\*)")->setPushContext("Name");
    generator.newContext("Name");
    generator.addExpression(";")->setPopAction();
    generator.generateLexer();

    auto expected =
R"regexp(s0:'<'->s1;'['->push Tag accept 2;
s1:'<'->s1;else->push Tag accept 1;
s0:'*'->push Name;'>'->pop;'@'->s1;
s1:'@'->s1;else->push Name;
s0:';'->pop;
)regexp";
    ASSERT_EQ(generator.getDebugString(), expected);
}

// In a pushed context, a transition into the final state of a plain rule goes back to the start state of the context:
// only a pop rule prints "pop".
TEST(LexerDebugString, PlainRulesOfPushedContextPrintStartState) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression("x")->setPushContext("C");
    generator.newContext("C");
    generator.addExpression("a");
    generator.addExpression("b")->setPopAction();
    generator.generateLexer();

    auto expected =
R"regexp(s0:'x'->push C accept 1;
s0:'a'->s0;'b'->pop;
)regexp";
    ASSERT_EQ(generator.getDebugString(), expected);
}

// Each context's DFA is minimal: equivalent rules give the same states, whatever the leaves they are made of.
TEST_F(LexerFixture, MinimalDfaWithCycle) {
    auto expected =
R"regexp(s0:'a'->s1;
s1:'x'->s1;else->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "ax*" }));
    ASSERT_EQ(expected, generateDebugStr({ "a(xx)*x?" }));
}

TEST_F(LexerFixture, MinimalDfaMergesStatesFromDifferentLeaves) {
    auto expected =
R"regexp(s0:{'a','c'}->s1;
s1:'b'->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "(a|c)b" }));
    ASSERT_EQ(expected, generateDebugStr({ "(ab)|(cb)" }));
}

TEST_F(LexerFixture, MinimalDfaWithNegatedSet) {
    auto expected =
R"regexp(s0:}'a'{->s1;
s1:'x'->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "([^a]x)|(bx)" }));
}

// s1 and s2 have the same transitions but accept different lexemes: they are not merged.
TEST_F(LexerFixture, MinimalDfaKeepsStatesAcceptingDifferentLexemes) {
    auto expected =
R"regexp(s0:'a'->s1;'b'->s2;
s1:'c'->accept 3;else->accept 1;
s2:'c'->accept 3;else->accept 2;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "a", "b", "(a|b)c" }));
}

// A state equivalent to the initial state is the initial state.
TEST_F(LexerFixture, MinimalDfaGoesBackToInitialState) {
    auto expected =
R"regexp(s0:'a'->s1;'d'->accept 1;
s1:'b'->s2;
s2:'c'->s0;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "(abc)*d" }));
}

// Each context is minimized on its own: the same rules give the same states in each context.
TEST(LexerDebugString, MinimalDfaOfEachContext) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression("(ab)|(cb)");
    generator.addExpression("x")->setPushContext("C");
    generator.newContext("C");
    generator.addExpression("(ab)|(cb)");
    generator.addExpression("@")->setPushContext("D");
    generator.addExpression(";")->setPopAction();
    generator.newContext("D");
    generator.addExpression("(a|c)b");
    generator.addExpression(";")->setPopAction();
    generator.generateLexer();

    auto expected =
R"regexp(s0:{'a','c'}->s1;'x'->push C accept 2;
s1:'b'->accept 1;
s0:';'->pop;'@'->push D;{'a','c'}->s1;
s1:'b'->s0;
s0:';'->pop;{'a','c'}->s1;
s1:'b'->s0;
)regexp";
    ASSERT_EQ(expected, generator.getDebugString());
}

// The numbering of the states depends only on the rules, not on the memory or the ids of the tree nodes.
TEST(LexerDebugString, DebugStringIsDeterministic) {
    auto debugString = []() {
        NanoLexer::LexerGenerator generator("test");
        generator.addExpression("(while)|(for)|(if)");
        generator.addExpression("[a-z_][a-z_0-9]*");
        generator.addExpression(R"([0-9]+(\.[0-9]+)?)");
        generator.addExpression("(a(xx)*x?)|(b[^a]c)");
        generator.addExpression("[ ]+");
        generator.generateLexer();
        return generator.getDebugString();
    };
    auto first = debugString();
    ASSERT_FALSE(first.empty());
    ASSERT_EQ(first, debugString());
}

// Alternation binds looser than concatenation, which binds looser than the postfix operators.
TEST_F(LexerFixture, AlternationOfSequences) {
    ASSERT_EQ(generateDebugStr({ "(ab)|(cb)" }), generateDebugStr({ "ab|cb" }));
    ASSERT_EQ(generateDebugStr({ "(if)|(else)" }), generateDebugStr({ "if|else" }));
}

TEST_F(LexerFixture, PostfixBindsTighterThanConcatenationAndAlternation) {
    ASSERT_EQ(generateDebugStr({ "(a(b*))|c" }), generateDebugStr({ "ab*|c" }));
    auto expected =
R"regexp(s0:'a'->s1;
s1:['b'-'c']->s2;
s2:'d'->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "a(b|c)d" }));
}

// A macro is an atom, whatever its content.
TEST(LexerDebugString, MacroIsAnAtomInAlternationAndConcatenation) {
    auto debugString = [](const std::string& macro, const std::string& expression) {
        NanoLexer::LexerGenerator generator("test");
        if (!macro.empty())
            generator.addMacro(macro, "M");
        generator.addExpression(expression);
        generator.generateLexer();
        return generator.getDebugString();
    };
    ASSERT_EQ(debugString("", "(ab)|c"), debugString("ab", "{M}|c"));
    ASSERT_EQ(debugString("", "x(a|b)"), debugString("a|b", "x{M}"));
    ASSERT_EQ(debugString("", "(a|b)y"), debugString("a|b", "{M}y"));
}

namespace
{
    using Macros = std::vector<std::pair<std::string, std::string>>;    // {name, expression}

    // The debug string of a lexer with these macros and one rule.
    std::string debugStringWithMacros(const Macros& macros, const std::string& expression)
    {
        NanoLexer::LexerGenerator generator("test");
        for (const auto& [name, macro] : macros)
            generator.addMacro(macro, name);
        generator.addExpression(expression);
        generator.generateLexer();
        return generator.getDebugString();
    }
}

// The name of a macro is an identifier: it may contain digits and start with '_'.
TEST(LexerDebugString, MacroNameWithDigitOrLeadingUnderscore) {
    const Macros macros{ { "Hex2", "[0-9a-f]x|y" }, { "_Hex", "[0-9]z" }, { "Pair", "{Hex2}:" } };
    ASSERT_EQ(debugStringWithMacros({}, "a([0-9a-f]x|y)+"), debugStringWithMacros(macros, "a{Hex2}+"));
    ASSERT_EQ(debugStringWithMacros({}, "a([0-9]z)+"), debugStringWithMacros(macros, "a{_Hex}+"));
    ASSERT_EQ(debugStringWithMacros({}, "a(([0-9a-f]x|y):)b"), debugStringWithMacros(macros, "a{Pair}b"));           // in another macro
    ASSERT_EQ(debugStringWithMacros({}, "(?i:([0-9a-f]x|y))"), debugStringWithMacros(macros, "(?i:{Hex2})"));
}

// Braces that start with a digit are a repetition, also after a macro whose name contains a digit.
TEST(LexerDebugString, RepeatedMacroWhoseNameContainsADigit) {
    const Macros macros{ { "M2", "a|b" } };
    ASSERT_EQ(debugStringWithMacros({}, "(a|b)(a|b)"), debugStringWithMacros(macros, "{M2}{2}"));
    ASSERT_EQ(debugStringWithMacros({}, "(a|b)(a|b)(a|b)*"), debugStringWithMacros(macros, "{M2}{2,}"));
    ASSERT_EQ(debugStringWithMacros({}, "(a|b)(a|b)(a|b)?"), debugStringWithMacros(macros, "{M2}{2,3}"));
}

// The copies of a repeated expression are independent, even when it contains a '*'.
TEST_F(LexerFixture, RepeatedStarIsTheSameAsItsExpandedForm) {
    ASSERT_EQ(generateDebugStr({ "a*ba*b" }), generateDebugStr({ "(a*b){2}" }));
    ASSERT_EQ(generateDebugStr({ "a*ba*b(a*b)*" }), generateDebugStr({ "(a*b){2,}" }));
    ASSERT_EQ(generateDebugStr({ "a*b(a*b)?" }), generateDebugStr({ "(a*b){1,2}" }));
    ASSERT_EQ(generateDebugStr({ "(a*b)*c(a*b)*c" }), generateDebugStr({ "((a*b)*c){2}" }));
}

// So are the copies of a macro, in the rules of one context and of two.
TEST(LexerDebugString, MacroWithStarInOneContextIsTheSameAsItsContent) {
    auto debugString = [](const std::string& star) {
        NanoLexer::LexerGenerator generator("test");
        generator.addMacro("a*", "M");
        generator.addExpression(star + "b");
        generator.addExpression("x" + star + "c");
        generator.generateLexer();
        return generator.getDebugString();
    };
    ASSERT_EQ(debugString("a*"), debugString("{M}"));
}

TEST(LexerDebugString, MacroWithStarInTwoContextsIsTheSameAsItsContent) {
    auto debugString = [](const std::string& star) {
        NanoLexer::LexerGenerator generator("test");
        generator.addMacro("a*", "M");
        generator.addExpression(star + "b");
        generator.addExpression("\\(")->setPushContext("P");
        generator.newContext("P");
        generator.addExpression(star + "c")->setPopAction();
        generator.generateLexer();
        return generator.getDebugString();
    };
    ASSERT_EQ(debugString("a*"), debugString("{M}"));
}

// In a verbatim expression, '|' is an ordinary character.
TEST(LexerDebugString, VerbatimAlternationIsAPlainCharacter) {
    NanoLexer::LexerGenerator generator("test");
    generator.addVerbatimExpression("a|b");
    generator.generateLexer();
    auto expected =
R"regexp(s0:'a'->s1;
s1:'|'->s2;
s2:'b'->accept 1;
)regexp";
    ASSERT_EQ(expected, generator.getDebugString());
}

// Trailing context r/s. "back N": s has a fixed length, the last N characters of the match are given back. "keep N": only
// r has a fixed length, all but the first N characters are given back.
TEST_F(LexerFixture, TrailingContextGivesBackFixedLengthS) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'b'->accept 1 back 1;\n", generateDebugStr({ "a/b" }));
    ASSERT_EQ("s0:'a'->s1;\ns1:'a'->s1;'b'->accept 1 back 1;\n", generateDebugStr({ "a+/b" }));
}

TEST_F(LexerFixture, TrailingContextKeepsFixedLengthR) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'b'->s2;\ns2:'b'->s2;else->accept 1 keep 1;\n", generateDebugStr({ "a/b+" }));
}

TEST_F(LexerFixture, TrailingContextHasTheLowestPrecedence) {
    auto expected = "s0:['a'-'b']->s1;\ns1:['c'-'d']->accept 1 back 1;\n";
    ASSERT_EQ(expected, generateDebugStr({ "a|b/c|d" }));
    ASSERT_EQ(expected, generateDebugStr({ "(a|b)/(c|d)" }));
}

// The length given back by "x+/s": a wrong length for s changes it, a variable one is an error.
TEST_F(LexerFixture, FixedLengthOfTrailingContext) {
    auto givenBack = [this](const std::string& s) {
        auto debug = generateDebugStr({ "x+/" + s });
        auto pos = debug.find(" back ");
        return (pos == std::string::npos) ? std::string() : debug.substr(pos + 6, debug.find(';', pos) - pos - 6);
    };
    ASSERT_EQ("1", givenBack("."));
    ASSERT_EQ("1", givenBack("[^a]"));
    ASSERT_EQ("1", givenBack("\\d"));
    ASSERT_EQ("3", givenBack("a[bc]\\w"));
    ASSERT_EQ("2", givenBack("(ab|c.)"));
    ASSERT_EQ("6", givenBack("(ab){3}"));
    ASSERT_EQ("2", givenBack("a{2,2}"));
    ASSERT_EQ("4", givenBack("a(b|c){2}d"));
}

// In a pushed context too, and whatever the action of the rule. A pushing rule gives back before the push.
TEST(LexerDebugString, TrailingContextOfPushingPlainAndPopRules) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression("x+/y")->setPushContext("C");
    generator.newContext("C");
    generator.addExpression("a/bc");
    generator.addExpression("d/e+")->setPopAction();
    generator.addExpression("f/g")->setPushContext("D");
    generator.newContext("D");
    generator.addExpression("h")->setPopAction();
    generator.generateLexer();

    auto expected =
R"regexp(s0:'x'->s1;
s1:'x'->s1;'y'->push C back 1 accept 1;
s0:'a'->s1;'d'->s2;'f'->s3;
s1:'b'->s4;
s2:'e'->s5;
s3:'g'->push D back 1;
s4:'c'->s0 back 2;
s5:'e'->s5;else->pop keep 1;
s0:'h'->pop;
)regexp";
    ASSERT_EQ(expected, generator.getDebugString());
}

// '/' is an ordinary character inside brackets, escaped, quoted or in a verbatim expression.
TEST_F(LexerFixture, SlashAsOrdinaryCharacter) {
    auto expected = "s0:'/'->accept 1;\n";
    ASSERT_EQ(expected, generateDebugStr({ "[/]" }));
    ASSERT_EQ(expected, generateDebugStr({ "\\/" }));
    ASSERT_EQ(expected, generateDebugStr({ "\"/\"" }));
    ASSERT_EQ("s0:{'!','/'}->accept 1;\n", generateDebugStr({ "[!/]" }));
    ASSERT_EQ("s0:['!'-'/']->accept 1;\n", generateDebugStr({ "[!-/]" }));
    ASSERT_EQ("s0:['/'-'9']->accept 1;\n", generateDebugStr({ "[/-9]" }));
    ASSERT_EQ("s0:}'/'{->accept 1;\n", generateDebugStr({ "[^/]" }));

    NanoLexer::LexerGenerator generator("test");
    generator.addVerbatimExpression("/");
    generator.generateLexer();
    ASSERT_EQ(expected, generator.getDebugString());
}

// A macro may contain an ordinary '/', and counts as its content in the length of r or s.
TEST(LexerDebugString, TrailingContextWithMacros) {
    NanoLexer::LexerGenerator generator("test");
    generator.addMacro("[a-c]", "L");
    generator.addMacro("[/]\\/", "S");
    generator.addExpression("{L}+/{S}{L}");
    generator.generateLexer();
    ASSERT_EQ("s0:['a'-'c']->s1;\ns1:'/'->s2;['a'-'c']->s1;\ns2:'/'->s3;\ns3:['a'-'c']->accept 1 back 3;\n", generator.getDebugString());
}

// Anchor r$. The '\n' is given back; at the end of the input ("eof"), there is nothing to give back.
TEST_F(LexerFixture, LineEndAnchor) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'\\n'->accept 1 back 1;eof->accept 1;\n", generateDebugStr({ "a$" }));
    ASSERT_EQ("s0:['a'-'b']->s1;\ns1:'\\n'->accept 1 back 1;eof->accept 1;\n", generateDebugStr({ "a|b$" }));
    ASSERT_EQ("s0:['a'-'z']->s1;\ns1:'\\n'->accept 1 back 1;['a'-'z']->s1;eof->accept 1;else->accept 2;\n", generateDebugStr({ "[a-z]+$", "[a-z]+" }));
    ASSERT_EQ("s0:['a'-'z']->s1;\ns1:'\\n'->accept 2 back 1;['a'-'z']->s1;eof->accept 2;else->accept 1;\n", generateDebugStr({ "[a-z]+", "[a-z]+$" }));
}

// "a$" and "b\n" followed by the same characters: the states after 'a' and 'b' differ only at the end of the input
TEST_F(LexerFixture, StatesDifferingAtTheEndOfInputAreNotMerged) {
    ASSERT_EQ("s0:'a'->s1;'b'->s2;\ns1:'\\n'->accept 1;eof->accept 2;\ns2:'\\n'->accept 1;\n", generateDebugStr({ "(a|b)\\n", "a$" }));
}

TEST(LexerDebugString, LineEndAnchorOfPushingPlainAndPopRules) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression("x$")->setPushContext("C");
    generator.newContext("C");
    generator.addExpression("a$");
    generator.addExpression("b$")->setPopAction();
    generator.addExpression("c$")->setPushContext("D");
    generator.newContext("D");
    generator.addExpression("d")->setPopAction();
    generator.generateLexer();

    auto expected =
R"regexp(s0:'x'->s1;
s1:'\n'->push C back 1 accept 1;eof->push C accept 1;
s0:'a'->s1;'b'->s2;'c'->s3;
s1:'\n'->s0 back 1;eof->s0;
s2:'\n'->pop back 1;eof->pop;
s3:'\n'->push D back 1;eof->push D;
s0:'d'->pop;
)regexp";
    ASSERT_EQ(expected, generator.getDebugString());
}

// only an unescaped, unquoted '$' ending the rule is the anchor
TEST_F(LexerFixture, OrdinaryDollar) {
    auto expected = "s0:'$'->accept 1;\n";
    ASSERT_EQ(expected, generateDebugStr({ "\\$" }));
    ASSERT_EQ(expected, generateDebugStr({ "\"$\"" }));
    ASSERT_EQ(expected, generateDebugStr({ "[$]" }));
    ASSERT_EQ(expected, generateDebugStr({ "($)" }));
    ASSERT_EQ("s0:'a'->s1;'b'->accept 1;\ns1:'$'->accept 1;\n", generateDebugStr({ "a$|b" }));
    ASSERT_EQ("s0:'a'->s1;\ns1:'$'->s2;\ns2:'b'->accept 1 back 1;\n", generateDebugStr({ "a$/b" }));
    ASSERT_EQ(generateDebugStr({ "(\\$)$" }), generateDebugStr({ "$$" }));
    // an escaped backslash before the anchor
    ASSERT_EQ(generateDebugStr({ "[\\\\]$" }), generateDebugStr({ "\\\\$" }));

    NanoLexer::LexerGenerator verbatim("test");
    verbatim.addVerbatimExpression("$", "dollar");
    verbatim.generateLexer();
    ASSERT_EQ(expected, verbatim.getDebugString());
}

// Anchor ^r. The first line gives the two initial states: at the beginning of a line, and anywhere else.
TEST_F(LexerFixture, LineStartAnchor) {
    ASSERT_EQ("^->s0;else->fail;\ns0:'a'->accept 1;\n", generateDebugStr({ "^a" }));
    ASSERT_EQ(generateDebugStr({ "^(a|b)" }), generateDebugStr({ "^a|b" }));
    ASSERT_EQ("^->s0;else->s1;\ns0:'#'->s2;'a'->s3;\ns1:{'#','a'}->s3;\ns2:'#'->s3;'a'->s4;else->accept 2;\ns3:{'#','a'}->s3;else->accept 2;\ns4:{'#','a'}->s3;else->accept 1;\n",
              generateDebugStr({ "^#a", "[a#]+" }));
    ASSERT_EQ("^->s0;else->fail;\ns0:'a'->s1;\ns1:'b'->accept 1 back 1;\n", generateDebugStr({ "^a/b" }));
    ASSERT_EQ("^->s0;else->fail;\ns0:'a'->s1;\ns1:'\\n'->accept 1 back 1;eof->accept 1;\n", generateDebugStr({ "^a$" }));
}

// the rules ^r change nothing: one initial state is enough
TEST_F(LexerFixture, LineStartAnchorThatNeverWins) {
    ASSERT_EQ("s0:'a'->accept 1;\n", generateDebugStr({ "a", "^a" }));
}

TEST(LexerDebugString, LineStartAnchorInPushedContext) {
    NanoLexer::LexerGenerator generator("test");
    generator.addExpression("x")->setPushContext("C");
    generator.newContext("C");
    generator.addExpression("^a");
    generator.addExpression("b+");
    generator.addExpression("^c")->setPopAction();
    generator.generateLexer();
    auto expected =
R"regexp(s0:'x'->push C accept 1;
^->s0;else->s1;
s0:'a'->start;'b'->s2;'c'->pop;
s1:'b'->s2;
s2:'b'->s2;else->start;
)regexp";
    ASSERT_EQ(expected, generator.getDebugString());
}

TEST_F(LexerFixture, OrdinaryCaret) {
    auto expected = "s0:'^'->accept 1;\n";
    ASSERT_EQ(expected, generateDebugStr({ "\\^" }));
    ASSERT_EQ(expected, generateDebugStr({ "\"^\"" }));
    ASSERT_EQ("s0:}'a'{->accept 1;\n", generateDebugStr({ "[^a]" }));

    NanoLexer::LexerGenerator verbatim("test");
    verbatim.addVerbatimExpression("^", "caret");
    verbatim.generateLexer();
    ASSERT_EQ(expected, verbatim.getDebugString());
}

// A rule that can match the empty text needs at least one character, even when it comes back to its first positions.
TEST_F(LexerFixture, NullableRuleComingBackToItsFirstPositions) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'a'->s1;else->accept 1;\n", generateDebugStr({ "a+" }));
    ASSERT_EQ(generateDebugStr({ "a+" }), generateDebugStr({ "a*" }));
    ASSERT_EQ(generateDebugStr({ "(ab)+" }), generateDebugStr({ "(ab)*" }));
    ASSERT_EQ(generateDebugStr({ "^#", "[a-z]+" }), generateDebugStr({ "^#", "[a-z]*" }));
}
