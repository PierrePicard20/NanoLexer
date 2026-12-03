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
