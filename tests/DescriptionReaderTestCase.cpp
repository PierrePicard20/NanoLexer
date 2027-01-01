// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include "../include/NanoLexer.h"
#include "DescriptionReader.h"

using namespace NanoLexer;

namespace
{
    std::string debugStringOf(LexerGenerator& generator)
    {
        generator.generateLexer();
        return generator.getDebugString();
    }

    std::vector<std::string> errorsOf(const std::string& text)
    {
        return readDescription(text, "test.nl").errors;
    }

    std::vector<std::string> warningsOf(const std::string& text)
    {
        return readDescription(text, "test.nl").warnings;
    }

    // Action of the rule named 'name' ('_lexeme_N', or the pattern when it is made only of letters) of a description
    // without errors; "<none>" when the rule has no action.
    std::string actionOf(const std::string& text, const std::string& name)
    {
        auto description = readDescription(text, "test.nl");
        if (!description.errors.empty())
            return description.errors.front();
        auto expression = description.generator->getExpression(name);
        if (!expression)
            return "<no rule>";
        return expression->hasOnMatchCode() ? expression->getOnMatchCode() : "<none>";
    }
}

TEST(DescriptionReaderTest, MainContextRulesMatchHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.addMacro("[0-9]", "ReaderDigit");
        handBuilt.addMacro("{ReaderDigit}+", "ReaderInteger");
        handBuilt.addExpression("[a-zA-Z]+");
        handBuilt.addExpression("{ReaderInteger}");
        handBuilt.addExpression("\"+\"");
        handBuilt.addExpression("\"/*\"");
        handBuilt.addExpression("[ \\t]+");
        handBuilt.addExpression("a\\ b");
        expected = debugStringOf(handBuilt);
    }

    auto description = readDescription(
R"nl(%name ReaderParsed
ReaderDigit     [0-9]
ReaderInteger   {ReaderDigit}+

%%
[a-zA-Z]+
{ReaderInteger}
"+"
"/*"
[ \t]+
a\ b
)nl", "test.nl");

    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_TRUE(description.generator);
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, TrailingSeparatorWithEmptyUserCodeIsAllowed) {
    auto description = readDescription("%%\nabc\n%%\n\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_TRUE(description.generator);
}

TEST(DescriptionReaderTest, CrLfLineEndingsAreAccepted) {
    auto description = readDescription("%name CrLf\r\n%%\r\nabc\r\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("CrLf", description.generator->getLexerName());
}

TEST(DescriptionReaderTest, NameDirectiveGivesLexerName) {
    auto description = readDescription("%name Arith\n%%\nabc\n", "dir/other.nl");
    ASSERT_TRUE(description.generator);
    ASSERT_EQ("Arith", description.generator->getLexerName());
}

TEST(DescriptionReaderTest, LexerNameDefaultsToFileBaseName) {
    auto description = readDescription("%%\nabc\n", "dir/Words.nl");
    ASSERT_TRUE(description.generator);
    ASSERT_EQ("Words", description.generator->getLexerName());
}

TEST(DescriptionReaderTest, InvalidFileBaseNameIsReported) {
    auto description = readDescription("%%\nabc\n", "my-lexer.nl");
    ASSERT_FALSE(description.generator);
    ASSERT_EQ(std::vector<std::string>{ "my-lexer.nl: invalid lexer name 'my-lexer', use %name to set one" }, description.errors);
}

TEST(DescriptionReaderTest, BadRegexInRuleIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): syntax error at row 5" }, errorsOf("%%\nabc\n\na|(b]|c\n"));
}

// The name of a macro is an identifier: it may contain digits and start with '_'.
TEST(DescriptionReaderTest, MacroNameWithDigitOrLeadingUnderscore) {
    LexerGenerator handBuilt("HandBuilt");
    handBuilt.addMacro("[0-9a-f]{2}", "Hex2");
    handBuilt.addMacro("x{Hex2}", "_Hex");
    handBuilt.addExpression("{Hex2}+");
    handBuilt.addExpression("{_Hex}");

    auto description = readDescription(
R"nl(%name Parsed
Hex2 [0-9a-f]{2}
_Hex x{Hex2}
%%
{Hex2}+
{_Hex}
)nl", "test.nl");

    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(debugStringOf(handBuilt), debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, UnknownMacroInRuleIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): Unknown macro identifier 'ReaderUndefined'" }, errorsOf("%%\n{ReaderUndefined}\n"));
}

TEST(DescriptionReaderTest, BadRegexInMacroIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): syntax error at row 5 in macro 'ReaderBad'" },
              errorsOf("%name BadMacro\nReaderBad a|(b]|c\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, MissingSeparatorIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl: missing '%%' between the definitions and rules sections" }, errorsOf("%name NoRules\n"));
}

TEST(DescriptionReaderTest, EmptyRulesSectionIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl: no rule in the rules section" }, errorsOf("%%\n\n%%\n"));
}

TEST(DescriptionReaderTest, TextAfterPatternIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): unexpected text after the pattern: 'def'" }, errorsOf("%%\nabc\nabc def\n"));
}

TEST(DescriptionReaderTest, IndentedRuleIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unexpected indented line, a pattern must start at column 0" }, errorsOf("%%\n  abc\n"));
}

TEST(DescriptionReaderTest, UnknownDirectiveIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): unknown directive '%foo'" }, errorsOf("%foo bar\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, MacroWithoutRegexIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): missing regular expression for macro 'Lonely'" }, errorsOf("Lonely\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, UserCodeSectionGivesMembers) {
    auto description = readDescription("%%\nabc\n%%\n    int x;\n\n%%\n    int y;\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("    int x;\n\n%%\n    int y;\n", description.generator->getMembers());
}

TEST(DescriptionReaderTest, BlankUserCodeSectionGivesNoMembers) {
    auto description = readDescription("%%\nabc\n%%\n  \n\t\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("", description.generator->getMembers());
}

TEST(DescriptionReaderTest, PrologueBlocksAreJoined) {
    auto description = readDescription(
        "%{\n#include <vector>\n  // %% and {Macro} are copied as is\n%}\nReaderPrologueDigit [0-9]\n%{ \n struct T;\n%}\t\n%%\n{ReaderPrologueDigit}\n",
        "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("#include <vector>\n  // %% and {Macro} are copied as is\n struct T;\n", description.generator->getPrologue());
}

TEST(DescriptionReaderTest, UnterminatedPrologueIsLocated) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): unterminated '%{' block, missing '%}'", "test.nl: missing '%%' between the definitions and rules sections" }),
              errorsOf("%name Unterminated\n%{\n#include <vector>\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, PrologueInRulesSectionIsReported) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): unknown directive '%{'" }, errorsOf("%%\nabc\n%{\n"));
}

TEST(DescriptionReaderTest, ErrorsAreSortedByLine) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): unknown directive '%foo'", "test.nl(4): syntax error at row 5" }),
              errorsOf("%name Sorted\n%foo\n%%\na|(b]|c\n"));
}

TEST(DescriptionReaderTest, SingleLineActionIsAttachedToItsRule) {
    auto text = "%%\nabc     { return getAcceptedLexeme(); }\ndef\n";
    ASSERT_EQ(" return getAcceptedLexeme(); ", actionOf(text, "abc"));
    ASSERT_EQ("<none>", actionOf(text, "def"));
}

TEST(DescriptionReaderTest, EmptyActionIsAnAction) {
    ASSERT_EQ("", actionOf("%%\nabc {}\n", "abc"));
}

TEST(DescriptionReaderTest, PatternWithBlankAndBracesIsNotAnAction) {
    ASSERT_EQ("{}", actionOf("%%\n\"{ }\"\t{{}}\n", "_lexeme_1"));
}

// Inside brackets, '"' is an ordinary character: it does not start a quoted string, and a blank after the brackets
// ends the pattern.
TEST(DescriptionReaderTest, QuoteInsideBracketsDoesNotHideTheAction) {
    ASSERT_EQ(" q(); ", actionOf("%%\n[\"] { q(); }\n", "_lexeme_1"));
    ASSERT_EQ(" q(); ", actionOf("%%\n[a\"b] { q(); }\n", "_lexeme_1"));
    ASSERT_EQ(" q(); ", actionOf("%%\n\\\" { q(); }\n", "_lexeme_1"));
    ASSERT_EQ(" q(); ", actionOf("%%\n\"a b\" { q(); }\n", "_lexeme_1"));
}

TEST(DescriptionReaderTest, MultiLineActionIsAttachedToItsRule) {
    auto text = "%%\nabc {\n    if (x) { y(); }\n}\ndef { z(); }\n";
    ASSERT_EQ("\n    if (x) { y(); }\n", actionOf(text, "abc"));
    ASSERT_EQ(" z(); ", actionOf(text, "def"));
}

TEST(DescriptionReaderTest, BracesInLiteralsAndCommentsDoNotEndAnAction) {
    std::string action = R"--( s = "}\"}"; c = '}'; d = '\''; e = '"'; // }
    /* } */ r = R"x(})" })x"; n = 1'000; )--";
    auto text = "%%\nabc {" + action + "}\ndef\n";
    ASSERT_EQ(action, actionOf(text, "abc"));
    ASSERT_EQ("<none>", actionOf(text, "def"));
}

TEST(DescriptionReaderTest, UnterminatedActionIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): unterminated action, missing '}'" }, errorsOf("%%\nabc\ndef { if (x) {\n}\n%%\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unterminated action, missing '}'" }, errorsOf("%%\nabc { // }\n"));
}

TEST(DescriptionReaderTest, TextAfterActionIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): unexpected text after the action: 'def'" }, errorsOf("%%\nabc {\n} def\n"));
}

TEST(DescriptionReaderTest, TypeEofAndUnknownConfigureTheGenerator) {
    auto description = readDescription("%%\n%type std::pair<int, int>\nabc\n<<EOF>>  { return {}; }\n<<UNKNOWN>> {\n  return { 1, 2 };\n}\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("std::pair<int, int>", description.generator->getReturnType());
    ASSERT_TRUE(description.generator->hasOnEof());
    ASSERT_EQ(" return {}; ", description.generator->getOnEof());
    ASSERT_TRUE(description.generator->hasOnUnknown());
    ASSERT_EQ("\n  return { 1, 2 };\n", description.generator->getOnUnknown());
    // <<EOF>> and <<UNKNOWN>> are not rules
    ASSERT_EQ(nullptr, description.generator->getExpression("_lexeme_2"));
}

TEST(DescriptionReaderTest, NoTypeGivesDefaultReturnTypeAndNoEofNorUnknownAction) {
    auto description = readDescription("%%\nabc\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ("", description.generator->getReturnType());
    ASSERT_FALSE(description.generator->hasOnEof());
    ASSERT_FALSE(description.generator->hasOnUnknown());
}

TEST(DescriptionReaderTest, TypeWithoutEofIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): missing <<EOF>> action, required with %type to return a 'Token' at the end of the input" },
              errorsOf("%%\nabc\n%type Token\n<<UNKNOWN>> {}\n"));
}

TEST(DescriptionReaderTest, TypeErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %type expects a type" }, errorsOf("%%\n%type\nabc\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): duplicate %type, already declared at line 2" },
              errorsOf("%%\n%type int\n%type long\nabc\n<<EOF>> { return 0; }\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): unknown directive '%type'" }, errorsOf("%type int\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, EofAndUnknownErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): <<EOF>> expects an action '{ ... }'" }, errorsOf("%%\nabc\n<<EOF>>\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): <<UNKNOWN>> expects an action '{ ... }'" }, errorsOf("%%\nabc\n<<UNKNOWN>> x\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(5): duplicate <<EOF>>, already declared at line 2" },
              errorsOf("%%\n<<EOF>> {\n}\nabc\n<<EOF>> {}\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): duplicate <<UNKNOWN>>, already declared at line 3" },
              errorsOf("%%\nabc\n<<UNKNOWN>> {}\n<<UNKNOWN>> {}\n"));
}

TEST(DescriptionReaderTest, DefaultActionErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): %default expects an action '{ ... }'" }, errorsOf("%%\nabc\n%default\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): duplicate %default, already declared at line 2" },
              errorsOf("%%\n%default {\n}\n%default {}\nabc\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): unknown directive '%default'" }, errorsOf("%default {}\n%%\nabc\n"));
}

TEST(DescriptionReaderTest, ContextsMatchHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderContextsHandBuilt", true);
        handBuilt.addExpression("[a-z]+");
        handBuilt.addExpression("\\/\\*")->setPushContext("Comment")->addOnMatchCode(" return getAcceptedLexeme(); ");
        handBuilt.addExpression("\"\\\"\"")->setPushContext("String");
        handBuilt.newContext("Comment");
        handBuilt.addExpression("[^\\*]+");
        handBuilt.addExpression("\\*\\/")->setPopAction();
        handBuilt.addExpression("\\*");
        handBuilt.newContext("Escape");
        handBuilt.addExpression(".")->setPopAction();
        handBuilt.newContext("String");
        handBuilt.addExpression("[^\\\"\\\\]+");
        handBuilt.addExpression("\\\\")->setPushContext("Escape")->addOnMatchCode(" escapes++; ");
        handBuilt.addExpression("\"\\\"\"")->setPopAction();
        expected = debugStringOf(handBuilt);
    }

    auto description = readDescription(
R"nl(%name ReaderContextsParsed
%%
[a-z]+
\/\*     %push Comment   { return getAcceptedLexeme(); }
"\""    %push String
<<UNKNOWN>>             { return getAcceptedLexeme(); }

%context Comment
[^\*]+
\*\/    %pop
\*

%context Escape
.       %pop

%context String
[^\"\\]+
\\      %push Escape    { escapes++; }
"\""    %pop
<<UNKNOWN>>             { failed = true; }
)nl", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    auto& generator = *description.generator;
    // getExpression() only finds the rules of the last context (String)
    auto escape = generator.getExpression("_lexeme_9");
    ASSERT_NE(nullptr, escape);
    ASSERT_NE(nullptr, generator.getExpression("_lexeme_8"));
    ASSERT_NE(nullptr, generator.getExpression("_lexeme_10"));
    ASSERT_EQ(LexerGenerator::ActionOnMatch::push, escape->getAction());
    ASSERT_EQ("Escape", escape->getPushedContext());
    ASSERT_EQ(" escapes++; ", escape->getOnMatchCode());
    ASSERT_EQ(LexerGenerator::ActionOnMatch::none, generator.getExpression("_lexeme_8")->getAction());
    ASSERT_EQ(LexerGenerator::ActionOnMatch::pop, generator.getExpression("_lexeme_10")->getAction());
    ASSERT_EQ(" return getAcceptedLexeme(); ", generator.getOnUnknown());	// the <<UNKNOWN>> of String is its failure code
    ASSERT_EQ(expected, debugStringOf(generator));
}

TEST(DescriptionReaderTest, ContextCommandErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown context 'Foo' in %push" }, errorsOf("%%\nabc %push Foo\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): unknown context 'Foo' in %push" },
              errorsOf("%%\na %push C\n%context C\nb %push Foo\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %pop not allowed in the main context" }, errorsOf("%%\nabc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %push expects a context name" }, errorsOf("%%\nabc %push\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %push expects a context name" }, errorsOf("%%\nabc %push { x; }\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown command '%begin', expected %name, %push or %pop" }, errorsOf("%%\nabc %begin C\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): unexpected text after the pattern: '%pop x'" },
              errorsOf("%%\na %push C\n%context C\nb %pop x\n"));
}

TEST(DescriptionReaderTest, ContextDeclarationErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(5): duplicate %context 'C', already declared at line 3" },
              errorsOf("%%\na %push C\n%context C\nb %pop\n%context C\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): %context expects a context name" }, errorsOf("%%\na\n%context\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): invalid context name 'my-context'" }, errorsOf("%%\na\n%context my-context\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): invalid context name 'main_context'" }, errorsOf("%%\na\n%context main_context\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): no rule in %context 'C'" }, errorsOf("%%\na %push C\n%context C\n<<UNKNOWN>> {}\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl: no rule in the main context" }, errorsOf("%%\n%context C\nb %pop\n"));
    // a %context with rules returns only through a %pop rule; a %context without rule only reports that it has none
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): no %pop rule in %context 'C'" }, errorsOf("%%\na %push C\n%context C\nb\nc %push C\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): unknown directive '%context'" }, errorsOf("%context C\n%%\na\n"));
}

// an action is accepted on any rule of a %context section: plain, %pop and %push rules
TEST(DescriptionReaderTest, ActionOnContextRuleIsAccepted) {
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\na %push C\n%context C\nb { x++; }\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\na %push C\n%context C\nb %pop {\n}\n"));
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\na %push C\n%context C\nb %push D { x++; }\nc %pop\n%context D\nd %pop\n"));
}

TEST(DescriptionReaderTest, ContextDirectiveErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): End of input action (addOnEof()) only allowed in the main context, not in context 'C'" },
              errorsOf("%%\na %push C\n%context C\n<<EOF>> {}\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): %default only allowed in the main context, not in %context 'C'" },
              errorsOf("%%\na %push C\n%context C\n%default {}\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(5): duplicate <<UNKNOWN>>, already declared at line 4" },
              errorsOf("%%\na %push C\n%context C\n<<UNKNOWN>> {}\n<<UNKNOWN>> {}\nb %pop\n"));
    // one <<UNKNOWN>> per context
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\na %push C\n<<UNKNOWN>> {}\n%context C\n<<UNKNOWN>> {}\nb %pop\n"));
}

// only a main-context action may return a value: 'return' in an action of a %context section warns, at the rule line
TEST(DescriptionReaderTest, ReturnInContextRuleActionWarns) {
    std::string message = "warning: action on a rule of %context 'Comment' contains 'return'; only main-context actions return a value";
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): " + message },
              warningsOf("%%\na %push Comment\n%context Comment\nb { return 1; }\nc %pop\n"));
    // the rule line, not the line of the 'return', for a multiline action; also on %pop and %push rules
    ASSERT_EQ((std::vector<std::string>{ "test.nl(4): " + message, "test.nl(7): " + message, "test.nl(8): " + message }),
              warningsOf("%%\na %push Comment\n%context Comment\nb {\n  x++;\n  return; }\nc %pop {return;}\nd %push D { if (x) return; }\n%context D\ne %pop\n"));
    // at the very start or end of the code
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): " + message },
              warningsOf("%%\na %push Comment\n%context Comment\nb { x; return}\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): " + message },
              warningsOf("%%\na %push Comment\n%context Comment\nb {return;}\nc %pop\n"));
    // in a comment or a string too (accepted false positive)
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): " + message },
              warningsOf("%%\na %push Comment\n%context Comment\nb { /* return */ }\nc %pop\n"));
}

TEST(DescriptionReaderTest, ReturnInContextUnknownActionWarns) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(5): warning: <<UNKNOWN>> action of %context 'Comment' contains 'return'; only main-context actions return a value" },
              warningsOf("%%\na %push Comment\n%context Comment\nb %pop\n<<UNKNOWN>> { return; }\n"));
}

TEST(DescriptionReaderTest, ReturnAsPartOfAWordDoesNotWarn) {
    ASSERT_EQ(std::vector<std::string>{}, warningsOf("%%\na %push C\n%context C\nb { returned++; return_code = 1; noreturn(); x = return2; }\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{}, warningsOf("%%\na %push C\n%context C\nb { _return = 2return; }\nc %pop\n"));
}

TEST(DescriptionReaderTest, ReturnInMainContextActionDoesNotWarn) {
    ASSERT_EQ(std::vector<std::string>{}, warningsOf("%%\na %push C { return getAcceptedLexeme(); }\nb { return getAcceptedLexeme(); }\n<<UNKNOWN>> { return; }\n%context C\nc %pop\n"));
}

TEST(DescriptionReaderTest, DescriptionWithOnlyWarningsYieldsGenerator) {
    auto description = readDescription("%%\na %push C\n%context C\nb %pop { return; }\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(1u, description.warnings.size());
    ASSERT_TRUE(description.generator);
}

// the content of the %state blocks, concatenated in order, gives the state members
TEST(DescriptionReaderTest, StateBlocksGiveStateMembers) {
    auto description = readDescription("%state { int line = 1; }\nDigit [0-9]\n%state {\n    std::vector<int> v; // }\n    int row;\n}\n%%\na\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(" int line = 1; \n\n    std::vector<int> v; // }\n    int row;\n\n", description.generator->getStateMembers());
    ASSERT_EQ("", readDescription("%%\na\n", "test.nl").generator->getStateMembers());
}

TEST(DescriptionReaderTest, StateBlockErrorsAreLocated) {
    // like an unterminated action, the block runs to the end of the file
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): unterminated %state block, missing '}'", "test.nl: missing '%%' between the definitions and rules sections" }),
              errorsOf("a [a]\n%state {\n int x;\n%%\nb\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): %state expects a block '{ ... }'" }, errorsOf("%state int x;\n%%\nb\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): unexpected text after the %state block: 'x'" }, errorsOf("%state { int a; } x\n%%\nb\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown directive '%state'" }, errorsOf("%%\n%state { int a; }\nb\n"));
}

TEST(DescriptionReaderTest, RecoveryDirectiveSetsUnknownRecovery) {
    ASSERT_EQ(LexerGenerator::UnknownRecovery::SkipAttempt, readDescription("%%\na\n", "test.nl").generator->getUnknownRecovery());
    ASSERT_EQ(LexerGenerator::UnknownRecovery::SkipAttempt, readDescription("%recovery attempt\n%%\na\n", "test.nl").generator->getUnknownRecovery());
    ASSERT_EQ(LexerGenerator::UnknownRecovery::SkipOneChar, readDescription("%recovery char\n%%\na\n", "test.nl").generator->getUnknownRecovery());
}

TEST(DescriptionReaderTest, RecoveryErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): invalid %recovery 'line', expected 'attempt' or 'char'" }, errorsOf("%recovery line\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): invalid %recovery '', expected 'attempt' or 'char'" }, errorsOf("%recovery\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): duplicate %recovery, already declared at line 1" }, errorsOf("%recovery char\n%recovery char\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown directive '%recovery'" }, errorsOf("%%\n%recovery char\nb\n"));
}

// description code using an internal name of the generated lexer (prefix _nl_) warns: in an action, at the rule line
TEST(DescriptionReaderTest, InternalNameInActionWarnsAtRuleLine) {
    for (std::string name : { "_nl_get", "_nl_nbRead", "_nl_lexer", "_nl_ctx_C", "_nl_" })
    {
        auto warning = "warning: '" + name + "' uses the prefix '_nl_' reserved for the generated lexer";
        ASSERT_EQ(std::vector<std::string>{ "test.nl(2): " + warning }, warningsOf("%%\na { x = " + name + "; }\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(3): " + warning }, warningsOf("%%\nb\na {\n  x++;\n  " + name + "(); }\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(4): " + warning },
                  warningsOf("%%\na %push C\n%context C\nb %pop {" + name + "}\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(3): " + warning }, warningsOf("%%\na\n%default { " + name + "; }\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(3): " + warning }, warningsOf("%%\na\n<<EOF>> { " + name + "; }\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(3): " + warning }, warningsOf("%%\na\n<<UNKNOWN>> { " + name + "; }\n")) << name;
        ASSERT_EQ(std::vector<std::string>{ "test.nl(5): " + warning },
                  warningsOf("%%\na %push C\n%context C\nb %pop\n<<UNKNOWN>> { " + name + "; }\n")) << name;
    }
}

// one warning per name and per checked text, in the order of their first occurrence; also next to the 'return' warning
TEST(DescriptionReaderTest, InternalNameWarnsOncePerText) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): warning: '_nl_get' uses the prefix '_nl_' reserved for the generated lexer",
                                         "test.nl(2): warning: '_nl_nbRead' uses the prefix '_nl_' reserved for the generated lexer",
                                         "test.nl(3): warning: '_nl_get' uses the prefix '_nl_' reserved for the generated lexer" }),
              warningsOf("%%\na { _nl_get(); _nl_nbRead++; _nl_get(); }\nb { _nl_get(); }\n"));
    ASSERT_EQ((std::vector<std::string>{ "test.nl(4): warning: action on a rule of %context 'C' contains 'return'; only main-context actions return a value",
                                         "test.nl(4): warning: '_nl_lexer' uses the prefix '_nl_' reserved for the generated lexer" }),
              warningsOf("%%\na %push C\n%context C\nb %pop { _nl_lexer; return; }\n"));
}

// in a %state block and in the user code section, an internal name warns at its own line
TEST(DescriptionReaderTest, InternalNameInStateAndUserCodeWarnsAtItsLine) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(3): warning: '_nl_nbRead' uses the prefix '_nl_' reserved for the generated lexer",
                                         "test.nl(5): warning: '_nl_onMatch' uses the prefix '_nl_' reserved for the generated lexer",
                                         "test.nl(6): warning: '_nl_get' uses the prefix '_nl_' reserved for the generated lexer" }),
              warningsOf("%state {\n  int a;\n  int b = _nl_nbRead; int c = _nl_nbRead;\n}\n%state { void _nl_onMatch(); }\n%state { int _nl_get; }\n%%\na\n"));
    ASSERT_EQ((std::vector<std::string>{ "test.nl(4): warning: '_nl_saved' uses the prefix '_nl_' reserved for the generated lexer",
                                         "test.nl(5): warning: '_nl_start' uses the prefix '_nl_' reserved for the generated lexer" }),
              warningsOf("%%\na\n%%\nint f() const { return _nl_saved.x + current.y; }\nauto g() { return _nl_start; }\n"));
}

// the former reserved words, qualified uses, the lexer API and identifiers merely containing the prefix do not warn
TEST(DescriptionReaderTest, OrdinaryNamesDoNotWarn) {
    ASSERT_EQ(std::vector<std::string>{},
              warningsOf("%%\na { x = getMatchLength() + getMatchString().size(); return getAcceptedLexeme(); }\n"
                         "b { x = std::get<0>(t) + ptr.get() + it->get() + y.lexer + nbRead + lexemeFound; }\n"
                         "c %push C { my_nl_x = a_nl_b + nl_count; }\n%context C\nd %pop\n%%\n"
                         "int getLine() const { return current.line + C + saved; }\n"));
    ASSERT_EQ(std::vector<std::string>{}, warningsOf("%state { int get, lexer, onMatch, main_context; }\n%%\na\n"));
}

TEST(DescriptionReaderTest, DescriptionWithOnlyInternalNameWarningsYieldsGenerator) {
    auto description = readDescription("%state { int x = _nl_nbRead; }\n%%\na { _nl_get(); }\n%%\nint y = _nl_lexer;\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(3u, description.warnings.size());
    ASSERT_TRUE(description.generator);
}

// a context may be named like a former internal name, but not main_context, the library's name of the main context
TEST(DescriptionReaderTest, ContextNamedLikeFormerInternalName) {
    for (std::string name : { "get", "lexer", "onMatch", "current", "nbRead" })
    {
        auto description = readDescription("%%\na %push " + name + "\n%context " + name + "\nb %pop\n", "test.nl");
        ASSERT_EQ(std::vector<std::string>{}, description.errors) << name;
        ASSERT_EQ(std::vector<std::string>{}, description.warnings) << name;
        ASSERT_TRUE(description.generator) << name;
    }
}

TEST(DescriptionReaderTest, NamedRulesMatchHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.addExpression("[a-z]+", "word");
        handBuilt.addExpression("if");
        handBuilt.addExpression("\\/\\*", "comment")->setPushContext("C");
        handBuilt.addExpression("\\\"", "string")->setPushContext("C")->addOnMatchCode(" x; ");
        handBuilt.addExpression("[0-9]+");
        handBuilt.addExpression("\\(", "open")->setPushContext("C")->addOnMatchCode(" y; ");
        handBuilt.addExpression("\\[", "bracket")->setPushContext("C");
        handBuilt.newContext("C");
        handBuilt.addExpression("end")->setPopAction();
        expected = debugStringOf(handBuilt);
    }
    auto description = readDescription("%%\n[a-z]+ %name word\nif\n\\/\\* %push C %name comment\n\\\" %name string %push C { x; }\n"
                                       "[0-9]+\n\\( %push C %name open { y; }\n\\[ %name bracket %push C\n%context C\nend %pop\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_NE(nullptr, description.generator->getExpression("end"));   // getExpression() only finds the rules of the last context
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, NameCommandErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %name expects a lexeme name" }, errorsOf("%%\nabc %name\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %name expects a lexeme name" }, errorsOf("%%\nabc %name { x; }\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %name expects a lexeme name" }, errorsOf("%%\nabc %name %push C\n%context C\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): invalid lexeme name '1abc'" }, errorsOf("%%\nabc %name 1abc\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): lexeme name 'eof' conflicts with the predefined lexeme 'eof_'" }, errorsOf("%%\nabc %name eof\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): lexeme name 'unknown' conflicts with the predefined lexeme 'unknown_'" },
              errorsOf("%%\nabc %name unknown\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): lexeme name '_lexeme_2' is reserved for generated names" },
              errorsOf("%%\nabc %name _lexeme_2\n[0-9]+\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): %name only allowed on a rule of the main context, not in %context 'C'" },
              errorsOf("%%\na %push C\n%context C\nb %pop %name close\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): duplicate %name on the rule" }, errorsOf("%%\nabc %name a %name b\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): duplicate %push on the rule" }, errorsOf("%%\nabc %push C %push C\n%context C\nb %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): duplicate %pop on the rule" }, errorsOf("%%\na %push C\n%context C\nb %pop %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): %push and %pop on the same rule" }, errorsOf("%%\na %push C\n%context C\nb %pop %push C\nc %pop\n"));
}

TEST(DescriptionReaderTest, DuplicateRuleNamesAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): duplicate lexeme name 'word', already used at line 2" },
              errorsOf("%%\n[a-z]+ %name word\n[0-9]+ %name word\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): duplicate lexeme name 'if', already used at line 2" }, errorsOf("%%\nif\nif\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): duplicate lexeme name 'if', already used at line 2" },
              errorsOf("%%\n[a-z]+ %name if\nif\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): duplicate lexeme name 'if', already used at line 2" },
              errorsOf("%%\nif\n[a-z]+ %name if\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(5): duplicate rule 'end' in %context 'C', already used at line 4" },
              errorsOf("%%\na %push C\n%context C\nend %pop\nend\n"));
    // the same word in two contexts is not a duplicate
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\nend %push C\n%context C\nend %pop\n"));
}

// a rule made of the word 'eof' or 'unknown' would be the predefined lexeme: the library error is located at the rule
TEST(DescriptionReaderTest, WordRuleNamedLikePredefinedLexemeIsLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(3): Generated lexeme name 'eof' conflicts with the predefined lexeme 'eof_', give the expression a name" },
              errorsOf("%%\nabc\neof\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): Generated lexeme name 'unknown' conflicts with the predefined lexeme 'unknown_', give the expression a name" },
              errorsOf("%%\nunknown\n"));
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%%\nabc\neof %name endOfFile\n"));
}

TEST(DescriptionReaderTest, TrailingContextMatchesHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.addMacro("[0-9]", "Digit");
        handBuilt.addExpression("{Digit}+/\\.\\.", "bound");
        handBuilt.addExpression("if/\\(")->addOnMatchCode(" x; ");
        handBuilt.addExpression("[/]|\\/=|\"//\"");
        handBuilt.addExpression("<+/[a-z]")->setPushContext("C");
        handBuilt.newContext("C");
        handBuilt.addExpression("a/b+");
        handBuilt.addExpression("c|d/e")->setPopAction();
        expected = debugStringOf(handBuilt);
    }
    auto description = readDescription("Digit [0-9]\n%%\n{Digit}+/\\.\\. %name bound\nif/\\( { x; }\n[/]|\\/=|\"//\"\n<+/[a-z] %push C\n"
                                       "%context C\na/b+\nc|d/e %pop\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, TrailingContextErrorsAreLocated) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(1): syntax error at row 2 in macro 'M'", "test.nl(3): syntax error at row 1",
                                         "test.nl(4): variable trailing context: r or s must have a fixed length",
                                         "test.nl(5): trailing context: r must not match the empty text" }),
              errorsOf("M a/b\n%%\n/\\*\na+/b+\na*/b\n"));
}

TEST(DescriptionReaderTest, LineEndAnchorMatchesHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.addMacro("[0-9]", "Digit");
        handBuilt.addExpression("{Digit}+$", "last");
        handBuilt.addExpression("a$")->addOnMatchCode(" x; ");
        handBuilt.addExpression("b\\$");
        handBuilt.addExpression("#$")->setPushContext("C");
        handBuilt.newContext("C");
        handBuilt.addExpression("[^\\n]+$")->setPopAction();
        expected = debugStringOf(handBuilt);
    }
    ASSERT_NE(std::string::npos, expected.find("eof->"));
    auto description = readDescription("Digit [0-9]\n%%\n{Digit}+$ %name last\na$ { x; }\nb\\$\n#$ %push C\n%context C\n[^\\n]+$ %pop\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, LineEndAnchorErrorsAreLocated) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(1): syntax error at row 2 in macro 'M'", "test.nl(3): syntax error at row 1",
                                         "test.nl(4): syntax error at row 4",
                                         "test.nl(5): end-of-line anchor: r$, r must not match the empty text" }),
              errorsOf("M a$\n%%\n$\na/b$\na*$\n"));
}

TEST(DescriptionReaderTest, LineStartAnchorMatchesHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.addMacro("[0-9]", "Digit");
        handBuilt.addExpression("^{Digit}+$", "number_line");
        handBuilt.addExpression("^a/b")->addOnMatchCode(" x; ");
        handBuilt.addExpression("\\^");
        handBuilt.addExpression("#")->setPushContext("C");
        handBuilt.newContext("C");
        handBuilt.addExpression("^c|d")->setPopAction();
        handBuilt.addExpression("[^c]");
        expected = debugStringOf(handBuilt);
    }
    ASSERT_NE(std::string::npos, expected.find("^->s0;"));
    auto description = readDescription("Digit [0-9]\n%%\n^{Digit}+$ %name number_line\n^a/b { x; }\n\\^\n# %push C\n%context C\n^c|d %pop\n[^c]\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, LineStartAnchorErrorsAreLocated) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(1): syntax error at row 1 in macro 'M'", "test.nl(3): syntax error at row 1",
                                         "test.nl(4): syntax error at row 3" }),
              errorsOf("M ^a\n%%\n^\na|^b\n"));
}

// a declared lexeme has no rule: it changes neither the automaton nor the ids of the rules
TEST(DescriptionReaderTest, DeclaredLexemesMatchHandBuiltGenerator) {
    std::string expected;
    {
        LexerGenerator handBuilt("ReaderHandBuilt");
        handBuilt.declareLexeme("regex");
        handBuilt.declareLexeme("template");
        handBuilt.declareLexeme("number");
        handBuilt.addExpression("[a-z]+", "word");
        handBuilt.addExpression("\\/", "slash");
        expected = debugStringOf(handBuilt);
    }
    std::string withoutDeclarations;
    {
        LexerGenerator plain("ReaderPlain");
        plain.addExpression("[a-z]+", "word");
        plain.addExpression("\\/", "slash");
        withoutDeclarations = debugStringOf(plain);
    }
    ASSERT_EQ(withoutDeclarations, expected);
    auto description = readDescription("%lexeme regex  template\n%lexeme\tnumber\n%%\n[a-z]+ %name word\n\\/ %name slash\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ((std::vector<std::string>{ "regex", "template", "number" }), description.generator->getDeclaredLexemes());
    ASSERT_EQ(expected, debugStringOf(*description.generator));
}

TEST(DescriptionReaderTest, DeclaredLexemeErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): %lexeme expects one or more lexeme names" }, errorsOf("%lexeme\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): invalid lexeme name '1regex'" }, errorsOf("%lexeme a 1regex\n%%\nb\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): lexeme name 'eof' conflicts with the predefined lexeme 'eof_'" }, errorsOf("%lexeme eof\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): lexeme name 'unknown' conflicts with the predefined lexeme 'unknown_'" },
              errorsOf("%lexeme unknown\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): lexeme name '_lexeme_1' is reserved for generated names" }, errorsOf("%lexeme _lexeme_1\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): duplicate lexeme 'regex', already declared at line 1" },
              errorsOf("%lexeme regex\n%lexeme regex\n%%\na\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): duplicate lexeme 'regex', already declared at line 1" }, errorsOf("%lexeme regex regex\n%%\na\n"));
    // a name of a main-context rule: given by %name, or generated
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): lexeme name 'word' already used by the rule at line 4" },
              errorsOf("%lexeme word\n%%\n[0-9]+\n[a-z]+ %name word\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(1): lexeme name 'if' already used by the rule at line 3" }, errorsOf("%lexeme if\n%%\nif\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown directive '%lexeme'" }, errorsOf("%%\n%lexeme regex\na\n"));
    // pushed-context rules produce no lexeme
    ASSERT_EQ(std::vector<std::string>{}, errorsOf("%lexeme end\n%%\na %push C\n%context C\nend %pop\n"));
}
