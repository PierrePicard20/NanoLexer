#include <gtest\gtest.h>
#include <UnicodeLexer.h>
#include "LexerFixture.h"
#include "../include/NanoLexer.h"

using namespace NanoLexer;

// Characters are code points (0-0x10FFFF): escapes \u{...} and \x{...}, UTF-8 in expressions, complements over all the
// code points. Non-ASCII characters of the expressions are written as UTF-8 bytes, independent of the source encoding.

TEST_F(LexerFixture, CodePointEscape) {
    auto expected =
R"regexp(s0:20013->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "\\u{4E2D}" }));
    ASSERT_EQ(expected, generateDebugStr({ "\\x{4E2D}" }));
    ASSERT_EQ(expected, generateDebugStr({ "\\u{4e2d}" }));
    ASSERT_EQ(expected, generateDebugStr({ "\\u{004E2D}" }));
    ASSERT_EQ(expected, generateDebugStr({ "\xE4\xB8\xAD" }));       // 中 in UTF-8
    ASSERT_EQ(expected, generateDebugStr({ "\\\xE4\xB8\xAD" }));     // escaped: the same character
    ASSERT_EQ(expected, generateDebugStr({ "\"\xE4\xB8\xAD\"" }));   // quoted
}

TEST_F(LexerFixture, CodePointEscapeBounds) {
    ASSERT_EQ("s0:0->accept 1;\n", generateDebugStr({ "\\u{0}" }));
    ASSERT_EQ("s0:1114111->accept 1;\n", generateDebugStr({ "\\u{10FFFF}" }));
    ASSERT_EQ("s0:'A'->accept 1;\n", generateDebugStr({ "\\x{41}" }));
    // \xHH keeps its meaning: exactly two hex digits
    ASSERT_EQ("s0:'A'->s1;\ns1:'1'->accept 1;\n", generateDebugStr({ "\\x411" }));
}

// UTF-8 sequences of 2, 3 and 4 bytes, each one code point
TEST_F(LexerFixture, Utf8InExpression) {
    ASSERT_EQ(generateDebugStr({ "\\u{E9}" }), generateDebugStr({ "\xC3\xA9" }));
    ASSERT_EQ("s0:233->accept 1;\n", generateDebugStr({ "\xC3\xA9" }));
    ASSERT_EQ(generateDebugStr({ "\\u{20AC}" }), generateDebugStr({ "\xE2\x82\xAC" }));
    ASSERT_EQ(generateDebugStr({ "\\u{1F600}" }), generateDebugStr({ "\xF0\x9F\x98\x80" }));
    ASSERT_EQ(generateDebugStr({ "[\\u{E0}-\\u{FF}]" }), generateDebugStr({ "[\xC3\xA0-\xC3\xBF]" }));
}

// no normalization: a decomposed é (e followed by U+0301) is two code points
TEST_F(LexerFixture, NoNormalization) {
    ASSERT_EQ("s0:'e'->s1;\ns1:769->accept 1;\n", generateDebugStr({ "e\xCC\x81" }));
}

// a surrogate is an isolated code unit: two of them are two characters, not the code point of the pair
TEST_F(LexerFixture, SurrogatesAreSingleCodeUnits) {
    ASSERT_EQ("s0:55357->s1;\ns1:56832->accept 1;\n", generateDebugStr({ "\\u{D83D}\\u{DE00}" }));
}

TEST_F(LexerFixture, CodePointRange) {
    auto expected =
R"regexp(s0:[19968-40959]->s1;
s1:[19968-40959]->s1;else->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "[\\u{4E00}-\\u{9FFF}]+" }));
}

// the complements are taken over 0-0x10FFFF
TEST_F(LexerFixture, ComplementsCoverAllCodePoints) {
    ASSERT_EQ("s0:}'\\n'{->accept 1;\n", generateDebugStr({ "." }));
    ASSERT_EQ(generateDebugStr({ "[\\u{0}-\\u{2F}\\u{3A}-\\u{10FFFF}]" }), generateDebugStr({ "[\\D]" }));
    ASSERT_EQ("s0:}['0'-'9']{->accept 1;\n", generateDebugStr({ "[\\D]" }));
    ASSERT_EQ(generateDebugStr({ "[^\\u{4E00}-\\u{9FFF}]" }), generateDebugStr({ "[\\u{0}-\\u{4DFF}\\u{A000}-\\u{10FFFF}]" }));
}

// 'X' is a letter, not the prefix of a hex escape as \x
TEST_F(LexerFixture, CapitalXIsALetter) {
    ASSERT_EQ("s0:'X'->s1;\ns1:'4'->s2;\ns2:'1'->accept 1;\n", generateDebugStr({ "X41" }));
}

namespace
{
    std::string expressionError(const std::string& expression)
    {
        LexerGenerator lexGen("test", true);
        try
        {
            lexGen.addExpression(expression, "e");
        }
        catch (const NanoLexerException& e)
        {
            return e.getMessages().front();
        }
        return "";
    }
}

TEST(CodePointErrorTest, InvalidCodePointEscape) {
    const std::string tooLarge = "Invalid code point escape (1 to 6 hex digits, at most 10FFFF) at row 2 in expression 'e'";
    ASSERT_EQ(tooLarge, expressionError("a\\u{110000}"));
    ASSERT_EQ(tooLarge, expressionError("a\\x{110000}"));
    ASSERT_EQ(tooLarge, expressionError("a\\u{0000041}"));      // 7 digits
    ASSERT_EQ(tooLarge, expressionError("a\\u{FFFFFFFFFFFF}"));
    const std::string noBrace = "Invalid code point escape (\\u{...} expected) at row 2 in expression 'e'";
    ASSERT_EQ(noBrace, expressionError("a\\u41"));
    ASSERT_EQ(noBrace, expressionError("a\\u"));
    ASSERT_EQ(noBrace, expressionError("a\\u{}"));
    ASSERT_EQ("syntax error at row 3 in expression 'e'", expressionError("a\\x{}"));
    ASSERT_EQ("syntax error at row 3 in expression 'e'", expressionError("a\\x{41"));
}

TEST(CodePointErrorTest, InvalidUtf8) {
    const std::string invalid = "Invalid UTF-8 at row 2 in expression 'e'";
    ASSERT_EQ(invalid, expressionError("a\x80"));               // continuation byte alone
    ASSERT_EQ(invalid, expressionError("a\xC3"));               // truncated
    ASSERT_EQ(invalid, expressionError("a\xC3z"));
    ASSERT_EQ(invalid, expressionError("a\xC0\x80"));           // overlong
    ASSERT_EQ(invalid, expressionError("a\xED\xA0\x80"));       // surrogate
    ASSERT_EQ(invalid, expressionError("a\xF4\x90\x80\x80"));   // above 10FFFF
    ASSERT_EQ(invalid, expressionError("a\\\x80"));
}

// one message for a run of invalid bytes
TEST(CodePointErrorTest, InvalidUtf8RunIsOneError) {
    LexerGenerator lexGen("test");
    lexGen.addExpression("a\xED\xA0\x80" "b", "e");
    try
    {
        lexGen.generateLexer();
        FAIL() << "Expected NanoLexerException";
    }
    catch (const NanoLexerException& e)
    {
        ASSERT_EQ(std::vector<std::string>{ "Invalid UTF-8 at row 2 in expression 'e'" }, e.getMessages());
    }
}

namespace
{
    using Lexer32 = UnicodeLexer<std::u32string>;

    std::vector<std::pair<Lexer32::Lexeme, std::u32string>> lexAll(const std::u32string& text)
    {
        Lexer32 lexer(text);
        std::vector<std::pair<Lexer32::Lexeme, std::u32string>> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer32::Lexeme::eof_; lex = lexer.lex())
            lexemes.emplace_back(lex, std::u32string(lexer.getMatchString()));
        return lexemes;
    }
}

// A lexer over std::u32string matches code points beyond U+00FF and beyond U+FFFF as single characters.
TEST(UnicodeLexerTest, MatchesCodePoints) {
    using L = Lexer32::Lexeme;
    std::u32string text = U"\u4E2D \u4E2D\u6587 \u00E9t\u00E9 \U0001F600\u00E8\U00010000";
    std::vector<std::pair<L, std::u32string>> expected = {
        {L::zhong_, U"\u4E2D"}, {L::space_, U" "}, {L::han_, U"\u4E2D\u6587"}, {L::space_, U" "},
        {L::eacute_, U"\u00E9"}, {L::word_, U"t"}, {L::eacute_, U"\u00E9"}, {L::space_, U" "},
        {L::grinning_, U"\U0001F600"}, {L::other_, U"\u00E8"}, {L::other_, U"\U00010000"} };
    ASSERT_EQ(expected, lexAll(text));
}

// With the option codeUnits, a std::string lexer reads bytes: the UTF-8 bytes of é are two characters below U+0100, so
// the rule on U+00E9 does not match them. Without it, they are decoded (tests/InputDecodingTestCase.cpp).
TEST(UnicodeLexerTest, StringLexerWithCodeUnitsReadsBytes) {
    using Lexer = UnicodeLexer<std::string>;
    std::string text = "\xC3\xA9";
    Lexer lexer(text, { .codeUnits = true });
    ASSERT_EQ(Lexer::Lexeme::other_, lexer.lex());
    ASSERT_EQ("\xC3", lexer.getMatchString());
    ASSERT_EQ(Lexer::Lexeme::other_, lexer.lex());
    ASSERT_EQ("\xA9", lexer.getMatchString());
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}
