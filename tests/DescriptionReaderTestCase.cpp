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

    // Action of the n-th rule (1-based) of a description without errors; "<none>" when the rule has no action.
    std::string actionOf(const std::string& text, int n)
    {
        auto description = readDescription(text, "test.nl");
        if (!description.errors.empty())
            return description.errors.front();
        auto expression = description.generator->getExpression("_lexeme_" + std::to_string(n));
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
    auto text = "%%\nabc     { return accepted; }\ndef\n";
    ASSERT_EQ(" return accepted; ", actionOf(text, 1));
    ASSERT_EQ("<none>", actionOf(text, 2));
}

TEST(DescriptionReaderTest, EmptyActionIsAnAction) {
    ASSERT_EQ("", actionOf("%%\nabc {}\n", 1));
}

TEST(DescriptionReaderTest, PatternWithBlankAndBracesIsNotAnAction) {
    ASSERT_EQ("{}", actionOf("%%\n\"{ }\"\t{{}}\n", 1));
}

TEST(DescriptionReaderTest, MultiLineActionIsAttachedToItsRule) {
    auto text = "%%\nabc {\n    if (x) { y(); }\n}\ndef { z(); }\n";
    ASSERT_EQ("\n    if (x) { y(); }\n", actionOf(text, 1));
    ASSERT_EQ(" z(); ", actionOf(text, 2));
}

TEST(DescriptionReaderTest, BracesInLiteralsAndCommentsDoNotEndAnAction) {
    std::string action = R"--( s = "}\"}"; c = '}'; d = '\''; e = '"'; // }
    /* } */ r = R"x(})" })x"; n = 1'000; )--";
    auto text = "%%\nabc {" + action + "}\ndef\n";
    ASSERT_EQ(action, actionOf(text, 1));
    ASSERT_EQ("<none>", actionOf(text, 2));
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
        handBuilt.addExpression("/\\*")->setPushContext("Comment")->addOnMatchCode(" return accepted; ");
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
/\*     %push Comment   { return accepted; }
"\""    %push String
<<UNKNOWN>>             { return accepted; }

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
    ASSERT_EQ(" return accepted; ", generator.getOnUnknown());	// the <<UNKNOWN>> of String is its failure code
    ASSERT_EQ(expected, debugStringOf(generator));
}

TEST(DescriptionReaderTest, ContextCommandErrorsAreLocated) {
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown context 'Foo' in %push" }, errorsOf("%%\nabc %push Foo\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(4): unknown context 'Foo' in %push" },
              errorsOf("%%\na %push C\n%context C\nb %push Foo\nc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %pop not allowed in the main context" }, errorsOf("%%\nabc %pop\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %push expects a context name" }, errorsOf("%%\nabc %push\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): %push expects a context name" }, errorsOf("%%\nabc %push { x; }\n"));
    ASSERT_EQ(std::vector<std::string>{ "test.nl(2): unknown command '%begin', expected %push or %pop" }, errorsOf("%%\nabc %begin C\n"));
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
    ASSERT_EQ(std::vector<std::string>{}, warningsOf("%%\na %push C { return accepted; }\nb { return accepted; }\n<<UNKNOWN>> { return; }\n%context C\nc %pop\n"));
}

TEST(DescriptionReaderTest, DescriptionWithOnlyWarningsYieldsGenerator) {
    auto description = readDescription("%%\na %push C\n%context C\nb %pop { return; }\n", "test.nl");
    ASSERT_EQ(std::vector<std::string>{}, description.errors);
    ASSERT_EQ(1u, description.warnings.size());
    ASSERT_TRUE(description.generator);
}
