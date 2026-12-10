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
    strings exprRegs{ "[0-9]+$", "[0-9]+€" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
R"regexp(s0:['0'-'9']->s1;
s1:'$'->accept 1;128->accept 2;['0'-'9']->s1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lexer03) {
    strings exprRegs{ "[0-9]+$", "[0-9]+5" };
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
    std::vector<strings> exprRegs{ {}, { "[^\\*]+", "\\*", "\\*/" } }; // matches the content of C multiline comment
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
