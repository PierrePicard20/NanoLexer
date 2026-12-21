#include <gtest\gtest.h>
#include <NlQuotesLexer.h>
#include <VerbatimLexer.h>
#include "LexerFixture.h"
#include "checkLexemes.h"
#include "../include/NanoLexer.h"

using namespace NanoLexer;

// Between quotes, every character stands for itself, except '"', which ends the string, and the escapes introduced by
// '\': the character escapes keep their meaning, the class escapes are an error.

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

TEST(QuotedStringErrorTest, ClassEscapeIsAnError) {
    ASSERT_EQ("Class escape '\\d' between quotes (write '\\\\d' for the text, or move the class out of the quotes) at row 3 in expression 'e'",
        expressionError("a\"\\d\""));
}

TEST(QuotedStringErrorTest, UnterminatedQuoteIsAnError) {
    ASSERT_EQ("Unterminated quoted string at row 1 in expression 'e'", expressionError("\"abc"));
    ASSERT_EQ("Unterminated quoted string at row 3 in expression 'e'", expressionError("ab\"c"));
    ASSERT_EQ("Unterminated quoted string at row 1 in expression 'e'", expressionError("\"\\\""));     // "\" : the quote is escaped
    ASSERT_EQ("Unterminated quoted string at row 4 in expression 'e'", expressionError("\"a\"\""));
}

TEST(QuotedStringErrorTest, EveryClassEscapeIsAnError) {
    for (const std::string escape : { "\\w", "\\s", "\\D", "\\W", "\\S" })
        ASSERT_EQ("Class escape '" + escape + "' between quotes (write '\\" + escape + "' for the text, or move the class out of the quotes) at row 2 in expression 'e'",
            expressionError("\"" + escape + "\""));
}

// The character escapes keep their meaning between quotes; the operators are ordinary characters.
TEST_F(LexerFixture, QuotedStringKeepsCharacterEscapes) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'*'->accept 1;\n", generateDebugStr({ "\"a*\"" }));
    ASSERT_EQ("s0:'a'->s1;\ns1:'\"'->s2;\ns2:'b'->accept 1;\n", generateDebugStr({ "\"a\\\"b\"" }));
    ASSERT_EQ("s0:'A'->accept 1;\n", generateDebugStr({ "\"\\x41\"" }));
    ASSERT_EQ("s0:20013->accept 1;\n", generateDebugStr({ "\"\\u{4E2D}\"" }));
    ASSERT_EQ(generateDebugStr({ "\\n" }), generateDebugStr({ "\"\\n\"" }));
    ASSERT_EQ(generateDebugStr({ "\\t" }), generateDebugStr({ "\"\\t\"" }));
    ASSERT_EQ("s0:'\\\\'->s1;\ns1:'d'->accept 1;\n", generateDebugStr({ "\"\\\\d\"" }));     // "\\d": the text \d
}

// A macro reference between quotes is text, whether the macro exists or not.
TEST_F(LexerFixture, QuotedMacroReferenceIsText) {
    auto expected = "s0:'x'->s1;\ns1:'{'->s2;\ns2:'L'->s3;\ns3:'}'->accept 1;\n";
    ASSERT_EQ(expected, generateDebugStr({ "x\"{L}\"" }));

    LexerGenerator generator("test");
    generator.addMacro("[0-9]", "L");
    generator.addExpression("x\"{L}\"");
    generator.generateLexer();
    ASSERT_EQ(expected, generator.getDebugString());
}

// A POSIX class between quotes is text.
TEST_F(LexerFixture, QuotedPosixClassIsText) {
    ASSERT_EQ("s0:'['->s1;\ns1:':'->s2;\ns2:'d'->s3;\ns3:'i'->s4;\ns4:'g'->s5;\ns5:'i'->s6;\ns6:'t'->s7;\ns7:':'->s8;\ns8:']'->accept 1;\n",
        generateDebugStr({ "\"[:digit:]\"" }));
}

// Inside brackets, '"' is an ordinary character.
TEST_F(LexerFixture, QuoteInsideBracketsIsACharacter) {
    ASSERT_EQ("s0:'\"'->accept 1;\n", generateDebugStr({ "[\"]" }));
    ASSERT_EQ("s0:'\"'->accept 1;\n", generateDebugStr({ "[\\\"]" }));
    ASSERT_EQ("s0:{'\"',['a'-'b']}->accept 1;\n", generateDebugStr({ "[a\"b]" }));
    ASSERT_EQ("s0:'\"'->s1;\ns1:'a'->accept 1;\n", generateDebugStr({ "[\"]\"a\"" }));   // a quoted string after the brackets
}

namespace
{
    std::string verbatimDebugString(const std::string& text)
    {
        LexerGenerator generator("test");
        generator.addMacro("[0-9]", "L");
        generator.addVerbatimExpression(text, "v");
        generator.generateLexer();
        return generator.getDebugString();
    }
}

// A verbatim expression matches exactly its text, whatever it contains.
TEST(VerbatimExpressionTest, MatchesExactlyItsText) {
    ASSERT_EQ("s0:'\\\\'->s1;\ns1:'d'->accept 1;\n", verbatimDebugString("\\d"));
    ASSERT_EQ("s0:'{'->s1;\ns1:'L'->s2;\ns2:'}'->accept 1;\n", verbatimDebugString("{L}"));
    ASSERT_EQ("s0:'a'->s1;\ns1:'\"'->s2;\ns2:'b'->accept 1;\n", verbatimDebugString("a\"b"));
    ASSERT_EQ("s0:'\\\\'->accept 1;\n", verbatimDebugString("\\"));
    ASSERT_EQ("s0:'\"'->accept 1;\n", verbatimDebugString("\""));
    ASSERT_EQ("s0:'['->s1;\ns1:':'->s2;\ns2:'d'->s3;\ns3:'i'->s4;\ns4:'g'->s5;\ns5:'i'->s6;\ns6:'t'->s7;\ns7:':'->s8;\ns8:']'->accept 1;\n",
        verbatimDebugString("[:digit:]"));
    ASSERT_EQ("s0:'$'->accept 1;\n", verbatimDebugString("$"));
    ASSERT_EQ("s0:'^'->accept 1;\n", verbatimDebugString("^"));
    ASSERT_EQ("s0:233->accept 1;\n", verbatimDebugString("\xC3\xA9"));     // UTF-8
}

namespace
{
    // The first lexeme of 'text' and its match.
    template <typename Lexer>
    std::pair<typename Lexer::Lexeme, std::string> firstMatch(const std::string& text)
    {
        Lexer lexer(text);
        auto lexeme = lexer.lex();
        return { lexeme, std::string(lexer.getMatchString()) };
    }
}

// NlQuotes.nl: one rule per case of a quoted string, and the quote inside brackets; each matches its text.
TEST(QuotedStringMatchTest, QuotedStringsMatchTheirText) {
    using Lexer = NlQuotesLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("a* a\"b A A1 \xE4\xB8\xAD\n\t\\d x{L} [:digit:] a{2} \" a b $ ^", {
        {L::star_text_, "a*"}, {L::quote_text_, "a\"b"}, {L::hex_a_, "A"}, {L::hex_a_one_, "A1"},
        {L::zhong_, "\xE4\xB8\xAD"}, {L::newline_, "\n"}, {L::tab_, "\t"}, {L::backslash_d_, "\\d"},
        {L::macro_text_, "x{L}"}, {L::posix_text_, "[:digit:]"}, {L::count_text_, "a{2}"}, {L::quote_char_, "\""},
        {L::a_quote_b_, "a"}, {L::a_quote_b_, "b"}, {L::dollar_, "$"}, {L::caret_, "^"} });
}

// What the quoted texts would match if they were interpreted, and must not.
TEST(QuotedStringMatchTest, QuotedStringsMatchNothingElse) {
    using Lexer = NlQuotesLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ(L::a_quote_b_, firstMatch<Lexer>("aaa").first);          // "a*" is not a repetition
    ASSERT_EQ("a", firstMatch<Lexer>("aa").second);                     // "a{2}" is not a count
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("x5").first);             // x"{L}" does not expand the macro L
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("5").first);              // "\\d" and "[:digit:]" are not digit classes
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("d").first);
    ASSERT_EQ(L::hex_a_, firstMatch<Lexer>("A").first);                // "\x41" is A, "\x411" is A then 1
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("x").first);
}

// Verbatim expressions of the Verbatim lexer (testgen): each matches exactly its text.
TEST(QuotedStringMatchTest, VerbatimExpressionsMatchTheirText) {
    using Lexer = VerbatimLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("\\d {L} a\"b \\ \" [:digit:] $ ^ a|b \xC3\xA9", {
        {L::backslash_d_, "\\d"}, {L::space_, " "}, {L::macro_text_, "{L}"}, {L::space_, " "},
        {L::quote_text_, "a\"b"}, {L::space_, " "}, {L::backslash_, "\\"}, {L::space_, " "}, {L::quote_, "\""},
        {L::space_, " "}, {L::posix_text_, "[:digit:]"}, {L::space_, " "}, {L::dollar_, "$"}, {L::space_, " "},
        {L::caret_, "^"}, {L::space_, " "}, {L::alternation_text_, "a|b"}, {L::space_, " "}, {L::eacute_, "\xC3\xA9"} });
}

TEST(QuotedStringMatchTest, VerbatimExpressionsMatchNothingElse) {
    using Lexer = VerbatimLexer<std::string>;
    using L = Lexer::Lexeme;
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("5").first);              // "\d", "{L}" and "[:digit:]" are not digit classes
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("d").first);
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("a").first);              // "a|b" is not an alternation
    ASSERT_EQ(L::unknown_, firstMatch<Lexer>("b").first);
}

// A digit or a hex letter between quotes is a character: it is neither a count nor the end of an escape outside the
// quotes.
TEST(QuotedStringErrorTest, QuotedDigitsAreCharacters) {
    ASSERT_EQ("syntax error at row 4 in expression 'e'", expressionError("a{\"2\"}"));
    ASSERT_EQ("Invalid hexadecimal escape (\\xHH expected) at row 2 in expression 'e'", expressionError("\"\\x\"41"));
    ASSERT_EQ("Invalid hexadecimal escape (\\xHH expected) at row 2 in expression 'e'", expressionError("\"\\x4\""));
    ASSERT_EQ("Invalid code point escape (\\u{...} expected) at row 2 in expression 'e'", expressionError("\"\\u41\""));
}

TEST_F(LexerFixture, QuotedCountIsText) {
    ASSERT_EQ("s0:'a'->s1;\ns1:'{'->s2;\ns2:'2'->s3;\ns3:'}'->accept 1;\n", generateDebugStr({ "\"a{2}\"" }));
    ASSERT_EQ("s0:'A'->s1;\ns1:'1'->accept 1;\n", generateDebugStr({ "\"\\x411\"" }));     // \xHH: exactly two hex digits
}
