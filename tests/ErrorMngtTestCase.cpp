// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include "../include/NanoLexer.h"

using namespace NanoLexer;

#define CHECK_NANOLEXEREXCEPTION(c,m)       try\
                                            {\
                                                c;\
                                                FAIL() << "Expected NanoLexerException";\
                                            }\
                                            catch (const NanoLexerException& e)\
                                            {\
                                                EXPECT_STREQ(m, e.getMessages().front().c_str());\
                                            }\
                                            catch (...) {\
                                                FAIL() << "Expected NanoLexerException";\
                                            }

TEST(ErrorTest, TestDuplicateExpression) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello");
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("hello", "hello"), "Duplicate expression 'hello' in context 'main_context'");
}

TEST(ErrorTest, TestDuplicateContext) {
    LexerGenerator lexGen("test", true);
    lexGen.newContext("myContext");
    CHECK_NANOLEXEREXCEPTION(lexGen.newContext("myContext"), "Duplicate context name : 'myContext'");
}

static std::vector<std::string> generationErrors(LexerGenerator& lexGen)
{
    try
    {
        lexGen.generateLexer();
    }
    catch (const NanoLexerException& e)
    {
        return e.getMessages();
    }
    return {};
}

// without throwEarly, the duplicate is reported when generateLexer() ends, not by a crash
TEST(ErrorTest, TestDuplicateContextCollected) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("b")->setPopAction();
    lexGen.newContext("C");
    lexGen.addExpression("c")->setPopAction();
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'C'" }, generationErrors(lexGen));
}

// the rules of the duplicate are ignored: its missing pop rule is not reported, the other errors are
TEST(ErrorTest, TestDuplicateContextWithOtherErrors) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.addExpression("b")->setPushContext("Missing");
    lexGen.newContext("C");
    lexGen.addExpression("c")->setPopAction();
    lexGen.newContext("C");
    lexGen.addExpression("d");
    std::vector<std::string> expected{ "Duplicate context name : 'C'", "Unknown context name : 'Missing'" };
    ASSERT_EQ(expected, generationErrors(lexGen));
}

TEST(ErrorTest, TestDuplicateMainContext) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("a");
    CHECK_NANOLEXEREXCEPTION(lexGen.newContext("main_context"), "Duplicate context name : 'main_context'");
}

TEST(ErrorTest, TestDuplicateMainContextCollected) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a");
    lexGen.newContext("main_context");
    lexGen.addExpression("b");
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'main_context'" }, generationErrors(lexGen));
}

// what follows a duplicate is ignored: its end of input and unknown text actions are not checked
TEST(ErrorTest, TestDuplicateContextActionsIgnored) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("b")->setPopAction();
    lexGen.newContext("C");
    lexGen.addOnEof("return Lexeme::eof_;");
    lexGen.addOnUnknown("return Lexeme::unknown_;");
    lexGen.addOnCurrentContextFailure("return false;");
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'C'" }, generationErrors(lexGen));
}

// a duplicate main context is not the main context: its rules may use the predefined lexeme names
TEST(ErrorTest, TestDuplicateMainContextPredefinedName) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a");
    lexGen.newContext("main_context");
    lexGen.addExpression("eof");
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'main_context'" }, generationErrors(lexGen));
}

// with throwEarly, the rejected newContext() leaves the generator as it was: the main context stays open
TEST(ErrorTest, TestDuplicateMainContextKeepsState) {
    LexerGenerator lexGen("dupMainKeepsState", true);
    lexGen.addExpression("keep1");
    EXPECT_THROW(lexGen.newContext("main_context"), NanoLexerException);
    lexGen.addExpression("keep2");
    lexGen.generateLexer();

    LexerGenerator reference("dupMainKeepsStateReference", true);
    reference.addExpression("keep1");
    reference.addExpression("keep2");
    reference.generateLexer();
    ASSERT_EQ(reference.getDebugString(), lexGen.getDebugString());
}

// the main context is declared, but cannot be pushed
TEST(ErrorTest, TestPushMainContext) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("main_context");
    ASSERT_EQ(std::vector<std::string>{ "Unknown context name : 'main_context'" }, generationErrors(lexGen));
}

TEST(ErrorTest, TestUnresolvedContext) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello")->setPushContext("myContext");
    CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Unknown context name : 'myContext'");
}

// without throwEarly, the unknown context is reported when generateLexer() ends, not by a crash
TEST(ErrorTest, TestUnresolvedContextCollected) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("hello", "hello")->setPushContext("myContext");
    try
    {
        lexGen.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "Unknown context name : 'myContext'" }, e.getMessages());
    }
}

// the unknown context does not hide the other errors of the same call
TEST(ErrorTest, TestUnresolvedContextWithOtherErrors) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("Missing");
    lexGen.addExpression("b")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("c");
    try
    {
        lexGen.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        std::vector<std::string> expected{ "Unknown context name : 'Missing'", "Context 'C' has no pop rule (setPopAction())" };
        ASSERT_EQ(expected, e.getMessages());
    }
}

TEST(ErrorTest, TestPopError) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello")->setPopAction();
    CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Cannot set a pop action in main context on expression 'hello'");
}

// a pushed context can only return through a pop rule: without one, it always fails
TEST(ErrorTest, TestContextWithoutPop) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("b");
    CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Context 'C' has no pop rule (setPopAction())");
}

// the last context declared is built even without rules: a push to it is never silently dropped
TEST(ErrorTest, TestEmptyLastContext) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Context 'C' has no rule");
}

TEST(ErrorTest, TestEmptyLastContextCollected) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    ASSERT_EQ(std::vector<std::string>{ "Context 'C' has no rule" }, generationErrors(lexGen));
}

// an empty context followed by another one gets the same message, and no missing pop rule message
TEST(ErrorTest, TestEmptyContextFollowedByContext) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.addExpression("b")->setPushContext("D");
    lexGen.newContext("C");
    lexGen.newContext("D");
    lexGen.addExpression("d")->setPopAction();
    ASSERT_EQ(std::vector<std::string>{ "Context 'C' has no rule" }, generationErrors(lexGen));
}

TEST(ErrorTest, TestEmptyLastContextNotPushed) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a");
    lexGen.newContext("C");
    ASSERT_EQ(std::vector<std::string>{ "Context 'C' has no rule" }, generationErrors(lexGen));
}

TEST(ErrorTest, TestEmptyContextWithUnknownContext) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("Missing");
    lexGen.addExpression("b")->setPushContext("C");
    lexGen.newContext("C");
    std::vector<std::string> expected{ "Unknown context name : 'Missing'", "Context 'C' has no rule" };
    ASSERT_EQ(expected, generationErrors(lexGen));
}

// an empty duplicate context is dropped: only the duplicate is reported
TEST(ErrorTest, TestEmptyLastDuplicateContext) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("b")->setPopAction();
    lexGen.newContext("C");
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'C'" }, generationErrors(lexGen));
}

TEST(ErrorTest, TestEmptyLastDuplicateMainContext) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a");
    lexGen.newContext("main_context");
    ASSERT_EQ(std::vector<std::string>{ "Duplicate context name : 'main_context'" }, generationErrors(lexGen));
}

// a pop rule whose expression is invalid is still a pop rule: only the syntax error is reported
TEST(ErrorTest, TestInvalidPopRuleReportsOnlySyntaxError) {
    LexerGenerator lexGen("test", false);
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("b");
    lexGen.addExpression("c|(d]", "invalidPop")->setPopAction();
    try
    {
        lexGen.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "syntax error at row 5 in expression 'invalidPop'" }, e.getMessages());
    }
}

TEST(ErrorTest, TestExpressionSyntaxError) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("a|(b]|c", "myExpression"), "syntax error at row 5 in expression 'myExpression'");
}

TEST(ErrorTest, TestMacroSyntaxError) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("a|(b]|c", "myMacro"), "syntax error at row 5 in macro 'myMacro'");
}

// An empty alternative or an empty group is a syntax error.
TEST(ErrorTest, EmptyAlternativeIsASyntaxError) {
    LexerGenerator lexGen("test", true);
    EXPECT_THROW(lexGen.addExpression("a|", "trailing"), NanoLexerException);
    EXPECT_THROW(lexGen.addExpression("|a", "leading"), NanoLexerException);
    EXPECT_THROW(lexGen.addExpression("a||b", "middle"), NanoLexerException);
    EXPECT_THROW(lexGen.addExpression("()", "emptyGroup"), NanoLexerException);
    EXPECT_THROW(lexGen.addExpression("(a|)b", "emptyInGroup"), NanoLexerException);
}

TEST(ErrorTest, TestUnknownMacro) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("{myMacro}", "myExpression"), "Unknown macro identifier 'myMacro' in expression 'myExpression'");
}

TEST(ErrorTest, TestRepeat1) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("a{2,1}", "myExpression"), "Maximum occurence count must be greater than the minimum count in expression 'myExpression'");
}

TEST(ErrorTest, TestRepeat2) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("a{0,0}", "myExpression"), "Maximum occurence count must be greater than 0 in expression 'myExpression'");
}

TEST(ErrorTest, EmptyExpression1) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("", "myExpression"), "Invalid empty expression");
}

TEST(ErrorTest, EmptyName2) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("a", ""), "Invalid empty name");
}

TEST(ErrorTest, EmptyExpression2) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("", "myExpression"), "Invalid empty expression");
}

TEST(ErrorTest, ReturnTypeWithoutEofAction) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello");
    lexGen.setReturnType("Token");
    CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Missing end of input action (addOnEof()) with return type 'Token'");
}

TEST(ErrorTest, ReturnTypeWithEofAction) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello");
    lexGen.setReturnType("Token");
    lexGen.addOnEof("return Token();");
    lexGen.generateLexer();
}

TEST(ErrorTest, EofActionOutsideMainContext) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello");
    lexGen.newContext("myContext");
    CHECK_NANOLEXEREXCEPTION(lexGen.addOnEof("return Token();"), "End of input action (addOnEof()) only allowed in the main context, not in context 'myContext'");
}

TEST(ErrorTest, UnknownActionOutsideMainContext) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("hello", "hello");
    lexGen.newContext("myContext");
    CHECK_NANOLEXEREXCEPTION(lexGen.addOnUnknown("return Token();"), "Unknown text action (addOnUnknown()) only allowed in the main context, use addOnCurrentContextFailure() in context 'myContext'");
}

// an unnamed expression made only of letters is named after itself
TEST(ErrorTest, LettersOnlyExpressionIsItsOwnName) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("[a-z]+");
    lexGen.addExpression("\"if\"");
    lexGen.addExpression("While");
    ASSERT_NE(nullptr, lexGen.getExpression("_lexeme_1"));
    ASSERT_NE(nullptr, lexGen.getExpression("_lexeme_2"));
    ASSERT_NE(nullptr, lexGen.getExpression("While"));
    lexGen.addExpression("[0-9]+");
    ASSERT_NE(nullptr, lexGen.getExpression("_lexeme_4"));    // the numbering counts the named expressions
}

TEST(ErrorTest, DuplicateLettersOnlyExpression) {
    LexerGenerator lexGen("test", true);
    lexGen.addExpression("[a-z]+", "if");
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("if"), "Duplicate expression 'if' in context 'main_context'");
}

// eof_ and unknown_ are predefined elements of the Lexeme enum
TEST(ErrorTest, LettersOnlyExpressionNamedLikePredefinedLexeme) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("eof"), "Generated lexeme name 'eof' conflicts with the predefined lexeme 'eof_', give the expression a name");
    CHECK_NANOLEXEREXCEPTION(lexGen.addExpression("unknown"), "Generated lexeme name 'unknown' conflicts with the predefined lexeme 'unknown_', give the expression a name");
    lexGen.addExpression("eof", "endOfFile");
    lexGen.addExpression("a")->setPushContext("C");
    lexGen.newContext("C");
    lexGen.addExpression("eof")->setPopAction();    // not a lexeme: no conflict outside the main context
    ASSERT_NE(nullptr, lexGen.getExpression("eof"));
}

static std::string expressionError(const std::string& expr)
{
    LexerGenerator lexGen("test");
    lexGen.addExpression(expr, "myExpression");
    auto errors = generationErrors(lexGen);
    return errors.size() == 1 ? errors[0] : std::to_string(errors.size()) + " errors";
}

// The message gives the whole name, digits included. No macro can have a '-' in its name, but the error is the same.
TEST(ErrorTest, UnknownMacroIsNamedInFull) {
    ASSERT_EQ("Unknown macro identifier 'Hex2' in expression 'myExpression'", expressionError("{Hex2}"));
    ASSERT_EQ("Unknown macro identifier '_Hex' in expression 'myExpression'", expressionError("{_Hex}"));
    ASSERT_EQ("Unknown macro identifier 'My-Hex' in expression 'myExpression'", expressionError("{My-Hex}"));
}

// A macro cannot be used inside brackets.
TEST(ErrorTest, MacroReferenceInsideBracketsIsASyntaxError) {
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("[{a1}]"));
}

// '/' is an operator: one per rule, at its top level, between two expressions
TEST(ErrorTest, TrailingContextSyntaxErrors) {
    ASSERT_EQ("syntax error at row 4 in expression 'myExpression'", expressionError("a/b/c"));
    ASSERT_EQ("syntax error at row 5 in expression 'myExpression'", expressionError("a*/b/c*"));
    ASSERT_EQ("syntax error at row 3 in expression 'myExpression'", expressionError("(a/b)"));
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("/x"));
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("/\\*"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("x/"));
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("/"));
}

TEST(ErrorTest, TrailingContextInMacroIsASyntaxError) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("a/b", "myMacro"), "syntax error at row 2 in macro 'myMacro'");
}

TEST(ErrorTest, VariableTrailingContext) {
    const std::string expected = "variable trailing context: r or s must have a fixed length in expression 'myExpression'";
    for (std::string expr : { "a+/b+", "a+/b*", "a+/b?", "a+/b{2,}", "a+/b{1,2}", "a+/(b|cd)", "(a|bc)/d+", "ab?/cd?" })
        ASSERT_EQ(expected, expressionError(expr)) << expr;
}

// the lexeme would have a length of 0
TEST(ErrorTest, TrailingContextAfterEmptyText) {
    const std::string expected = "trailing context: r must not match the empty text in expression 'myExpression'";
    for (std::string expr : { "a*/b", "a?/b", "a{0,2}/b", "(a*|b)/c", "a*b*/c" })
        ASSERT_EQ(expected, expressionError(expr)) << expr;
}

TEST(ErrorTest, TrailingContextWithMacrosOfVariableLength) {
    LexerGenerator lexGen("test");
    lexGen.addMacro("a+", "A");
    lexGen.addExpression("{A}/b{A}", "myExpression");
    ASSERT_EQ(std::vector<std::string>{ "variable trailing context: r or s must have a fixed length in expression 'myExpression'" }, generationErrors(lexGen));
}

// without throwEarly, an expression or a macro without any valid part is reported when generateLexer() ends, not by a crash
TEST(ErrorTest, ExpressionWithoutTreeIsCollected) {
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("|a"));

    LexerGenerator lexGen("test");
    lexGen.addMacro("/\\*", "Broken");
    lexGen.addExpression("{Broken}", "a");
    lexGen.addExpression("x{Broken}*", "b");
    lexGen.addExpression("{Broken}/x", "c");
    lexGen.addExpression("y{Missing}z", "d");
    std::vector<std::string> expected{ "syntax error at row 1 in macro 'Broken'", "Unknown macro identifier 'Missing' in expression 'd'" };
    ASSERT_EQ(expected, generationErrors(lexGen));
}

// a final '$' is the end-of-line anchor: it needs something before it, and excludes a trailing context
TEST(ErrorTest, LineEndAnchorSyntaxErrors) {
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("$"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("^$"));
    ASSERT_EQ("syntax error at row 4 in expression 'myExpression'", expressionError("a/b$"));
    ASSERT_EQ("syntax error at row 3 in expression 'myExpression'", expressionError("a/$"));
    ASSERT_EQ("syntax error at row 3 in expression 'myExpression'", expressionError("a|$"));
}

TEST(ErrorTest, LineEndAnchorInMacroIsASyntaxError) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("a$", "myMacro"), "syntax error at row 2 in macro 'myMacro'");
}

// the lexeme would have a length of 0
TEST(ErrorTest, LineEndAnchorAfterEmptyText) {
    const std::string expected = "end-of-line anchor: r$, r must not match the empty text in expression 'myExpression'";
    for (std::string expr : { "a*$", "a?$", "a{0,2}$", "(a*|b)$" })
        ASSERT_EQ(expected, expressionError(expr)) << expr;
}

// '^' is the beginning-of-line anchor as the first character of a rule, and an error anywhere else
TEST(ErrorTest, LineStartAnchorSyntaxErrors) {
    ASSERT_EQ("syntax error at row 1 in expression 'myExpression'", expressionError("^"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("^^a"));
    ASSERT_EQ("syntax error at row 3 in expression 'myExpression'", expressionError("a|^b"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("a^"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("(^a)"));
    ASSERT_EQ("syntax error at row 2 in expression 'myExpression'", expressionError("^/a"));
    ASSERT_EQ("syntax error at row 3 in expression 'myExpression'", expressionError("a/^b"));
}

TEST(ErrorTest, LineStartAnchorInMacroIsASyntaxError) {
    LexerGenerator lexGen("test", true);
    CHECK_NANOLEXEREXCEPTION(lexGen.addMacro("^a", "myMacro"), "syntax error at row 1 in macro 'myMacro'");
}

// '^' matches no text: the errors of '/' and '$' are the same after it
TEST(ErrorTest, LineStartAnchorBeforeTrailingContextErrors) {
    ASSERT_EQ("trailing context: r must not match the empty text in expression 'myExpression'", expressionError("^a*/b"));
    ASSERT_EQ("variable trailing context: r or s must have a fixed length in expression 'myExpression'", expressionError("^a+/b+"));
    ASSERT_EQ("end-of-line anchor: r$, r must not match the empty text in expression 'myExpression'", expressionError("^a*$"));
}

TEST(ErrorTest, DeclaredLexemeNamingErrors) {
    LexerGenerator lexGen("test", true);
    lexGen.declareLexeme("regex");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme("regex"), "Duplicate declared lexeme 'regex'");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme(""), "Invalid empty name");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme("1regex"), "Invalid identifier '1regex'");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme("eof"), "Declared lexeme name 'eof' conflicts with the predefined lexeme 'eof_'");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme("unknown"), "Declared lexeme name 'unknown' conflicts with the predefined lexeme 'unknown_'");
    CHECK_NANOLEXEREXCEPTION(lexGen.declareLexeme("_lexeme_1"), "Declared lexeme name '_lexeme_1' is reserved for generated names");
    ASSERT_EQ(std::vector<std::string>{ "regex" }, lexGen.getDeclaredLexemes());
}

// the rules may be added before or after the declaration
TEST(ErrorTest, DeclaredLexemeNamedLikeAMainContextRule) {
    {
        LexerGenerator lexGen("test", true);
        lexGen.declareLexeme("if");
        lexGen.addExpression("if");
        CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Declared lexeme 'if' conflicts with the lexeme of a main-context rule");
    }
    {
        LexerGenerator lexGen("test", true);
        lexGen.addExpression("[a-z]+", "word");
        lexGen.declareLexeme("word");
        CHECK_NANOLEXEREXCEPTION(lexGen.generateLexer(), "Declared lexeme 'word' conflicts with the lexeme of a main-context rule");
    }
    {
        LexerGenerator lexGen("test", true);
        lexGen.declareLexeme("end");
        lexGen.addExpression("a")->setPushContext("C");
        lexGen.newContext("C");
        lexGen.addExpression("end")->setPopAction();    // not a lexeme
        lexGen.generateLexer();
    }
}
