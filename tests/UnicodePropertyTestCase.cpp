// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <NlUnicodeIdentifierLexer.h>
#include <KwUnicodeLexer.h>
#include <KwUnicodeTableLexer.h>
#include "LexerFixture.h"
#include "checkLexemes.h"
#include "setHelpers.h"
#include "DescriptionReader.h"
#include "../include/NanoLexer.h"
#include "../NanoLexer/UnicodeData.h"
#include "../NanoLexer/UnicodeProperties.h"
#include "../testgen/keywordLexerDefinitions.h"

using namespace NanoLexer;
using RegularExpression::Arena;
using RegularExpression::Set;
using RegularExpression::findUnicodeProperty;

// Unicode property classes: \p{...} and \P{...}. The expected members come from the Unicode Standard.

///////////////////////////////////////////////////////////////////////////////////////////////////
// In expressions

// White_Space of PropList.txt, whole
TEST_F(LexerFixture, PropertyClass) {
    ASSERT_EQ("s0:{['\\t'-'\\r'],' ',133,160,5760,[8192-8202],[8232-8233],8239,8287,12288}->accept 1;\n", generateDebugStr({ "\\p{White_Space}" }));
    ASSERT_EQ("s0:'\\t'->accept 1;\n", generateDebugStr({ "[^\\P{White_Space}\\n-\\u{10FFFF}]" }));
}

TEST_F(LexerFixture, PropertyClassComplement) {
    ASSERT_EQ("s0:}['\\t'-'\\r'],' ',133,160,5760,[8192-8202],[8232-8233],8239,8287,12288{->accept 1;\n", generateDebugStr({ "\\P{White_Space}" }));
    ASSERT_EQ(generateDebugStr({ "\\P{White_Space}" }), generateDebugStr({ "[^\\p{White_Space}]" }));
    ASSERT_EQ(generateDebugStr({ "\\P{White_Space}" }), generateDebugStr({ "[\\P{White_Space}]" }));
    ASSERT_EQ(generateDebugStr({ "\\p{White_Space}" }), generateDebugStr({ "[^\\P{White_Space}]" }));
}

TEST_F(LexerFixture, PropertyClassInBrackets) {
    ASSERT_EQ("s0:{['\\t'-'\\r'],' ','_','a',133,160,5760,[8192-8202],[8232-8233],8239,8287,12288}->accept 1;\n", generateDebugStr({ "[\\p{White_Space}_a]" }));
    ASSERT_EQ(generateDebugStr({ "[\\u{0}-\\u{7F}\\u{3000}]" }), generateDebugStr({ "[\\p{ASCII}\\u{3000}]" }));
}

TEST_F(LexerFixture, PropertyClassInMacroAndOperators) {
    LexerGenerator generator("test");
    generator.addMacro("\\p{Zl}", "L");         // U+2028 only
    generator.addExpression("{L}\\p{Zp}?");     // U+2029 only
    generator.generateLexer();
    ASSERT_EQ("s0:8232->s1;\ns1:8233->accept 1;else->accept 1;\n", generator.getDebugString());
}

// The whole alphabet and the empty set, alone and in brackets. Hrkt is a script without characters.
TEST_F(LexerFixture, WholeAndEmptyPropertyClasses) {
    auto whole = generateDebugStr({ "[\\u{0}-\\u{10FFFF}]" });
    for (const auto* expression : { "\\p{Any}", "[\\p{Any}]", "[a\\p{Any}]", "\\P{sc=Hrkt}", "[\\P{sc=Hrkt}]", "[^\\P{Any}]" })
        ASSERT_EQ(whole, generateDebugStr({ expression })) << expression;
    auto onlyA = generateDebugStr({ "a" });
    for (const auto* expression : { "a|\\P{Any}", "a|\\p{sc=Hrkt}", "[a\\P{Any}]", "[a\\p{sc=Hrkt}]", "a|[\\P{Any}]", "a|[^\\p{Any}]" })
        ASSERT_EQ(onlyA, generateDebugStr({ expression })) << expression;
}

TEST_F(LexerFixture, PropertyClassInPushedContext) {
    ASSERT_EQ(generateDebugStrMultiContext({ { "a" }, { "[\\u{2028}\\u{2029}]+", "b" } }, { {}, { 2 } }),
              generateDebugStrMultiContext({ { "a" }, { "[\\p{Zl}\\p{Zp}]+", "b" } }, { {}, { 2 } }));
}

TEST(UnicodePropertyTest, VerbatimExpressionIsText) {
    LexerGenerator generator("test");
    generator.addVerbatimExpression("\\p{L}", "v");
    generator.generateLexer();
    ASSERT_EQ("s0:'\\\\'->s1;\ns1:'p'->s2;\ns2:'{'->s3;\ns3:'L'->s4;\ns4:'}'->accept 1;\n", generator.getDebugString());
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Lookup

namespace
{
    class UnicodePropertyLookup : public ::testing::Test
    {
    protected:
        Arena arena;

        const Set* setOf(const std::string& text)
        {
            auto result = findUnicodeProperty(text, arena);
            EXPECT_TRUE(result.set) << text << ": " << result.error;
            return result.set ? result.set : RegularExpression::EmptySet::get();
        }

        void expectSame(const std::string& expected, const std::vector<std::string>& texts)
        {
            for (const auto& text : texts)
                EXPECT_TRUE(*setOf(expected) == *setOf(text)) << expected << " / " << text;
        }

        const Set* unionOf(const std::vector<std::string>& texts)
        {
            const Set* all = RegularExpression::EmptySet::get();
            for (const auto& text : texts)
                all = all->unionWith(setOf(text), arena);
            return all;
        }
    };
}

TEST_F(UnicodePropertyLookup, LooseMatchingAndAliases) {
    expectSame("Lu", { "uppercase letter", "Uppercase_Letter", "gc=lu", "General-Category = Lu", " LU ", "l_u" });
    expectSame("Nd", { "digit", "Decimal_Number", "gc=Digit" });
    expectSame("White_Space", { "WSpace", "space", "whitespace" });
    expectSame("ID_Start", { "IDS", "idstart" });
    expectSame("sc=Greek", { "Script=Grek", "script = GREEK" });
    expectSame("scx=Greek", { "Script_Extensions=Grek", "scriptextensions=greek" });
    expectSame("sc=Zinh", { "sc=Inherited", "sc=Qaai" });
    EXPECT_FALSE(*setOf("Lu") == *setOf("Ll"));
}

TEST_F(UnicodePropertyLookup, Groupings) {
    const std::vector<std::pair<std::string, std::vector<std::string>>> groupings = {
        { "L", { "Lu", "Ll", "Lt", "Lm", "Lo" } }, { "LC", { "Lu", "Ll", "Lt" } }, { "M", { "Mn", "Mc", "Me" } },
        { "N", { "Nd", "Nl", "No" } }, { "P", { "Pc", "Pd", "Ps", "Pe", "Pi", "Pf", "Po" } },
        { "S", { "Sm", "Sc", "Sk", "So" } }, { "Z", { "Zs", "Zl", "Zp" } }, { "C", { "Cc", "Cf", "Cs", "Co", "Cn" } } };
    for (const auto& [group, values] : groupings)
        EXPECT_TRUE(*setOf(group) == *unionOf(values)) << group;
    EXPECT_TRUE(*unionOf({ "L", "M", "N", "P", "S", "Z", "C" }) == *RegularExpression::WholeSet::get());
}

TEST_F(UnicodePropertyLookup, ComputedProperties) {
    EXPECT_TRUE(*setOf("Any") == RegularExpression::Interval(0, 0x10FFFF));
    EXPECT_TRUE(*setOf("ASCII") == RegularExpression::Interval(0, 0x7F));
    EXPECT_TRUE(*setOf("Assigned") == *setOf("Cn")->reverse(arena));
}

// Each property: some members, then some non-members, on several planes.
TEST_F(UnicodePropertyLookup, KnownMembers) {
    struct Case { std::string text; std::vector<long> members, others; };
    const std::vector<Case> cases = {
        { "Lu", { 'A', 0xC9, 0x391, 0x10400 }, { 'a', '1', 0x1C5, 0x10428 } },
        { "Ll", { 'z', 0xDF, 0x10428 }, { 'Z', 0x2B0 } },
        { "Lt", { 0x1C5, 0x1F88 }, { 'A' } },
        { "Lm", { 0x2B0, 0x3005 }, { 'a' } },
        { "Lo", { 0xAA, 0x5D0, 0x4E00, 0x9FFF, 0xAC00, 0xD7A3, 0x20000 }, { 'a', 0xD7A4 } },
        { "Mn", { 0x301, 0xE0100 }, { 0x903 } },
        { "Mc", { 0x903 }, { 0x301 } },
        { "Me", { 0x20DD }, { 0x301 } },
        { "Nd", { '0', '9', 0x663, 0x1D7CE }, { 0x2160, 0xB2 } },
        { "Nl", { 0x2160, 0x3007 }, { '1' } },
        { "No", { 0xB2, 0xBD }, { '1' } },
        { "Pc", { '_', 0x203F }, { '-' } },
        { "Pd", { '-', 0x2014 }, { '_' } },
        { "Ps", { '(', '[' }, { ')' } },
        { "Pe", { ')', '}' }, { '(' } },
        { "Pi", { 0xAB }, { 0xBB } },
        { "Pf", { 0xBB }, { 0xAB } },
        { "Po", { '!', '"' }, { '(' } },
        { "Sm", { '+', 0x2200 }, { '-' } },
        { "Sc", { '$', 0x20AC }, { '+' } },
        { "Sk", { '^', '`' }, { '$' } },
        { "So", { 0xA9, 0x1F600 }, { '+' } },
        { "Zs", { ' ', 0xA0, 0x3000 }, { '\t', 0x2028 } },
        { "Zl", { 0x2028 }, { 0x2029 } },
        { "Zp", { 0x2029 }, { 0x2028 } },
        { "Cc", { 0, '\n', 0x7F, 0x85 }, { ' ' } },
        { "Cf", { 0xAD, 0x200D, 0xFEFF, 0xE0001 }, { ' ' } },
        { "Cs", { 0xD800, 0xDFFF }, { 0xE000 } },
        { "Co", { 0xE000, 0xF8FF, 0x10FFFD }, { 0x10FFFE } },
        { "Cn", { 0x378, 0xFFFF, 0x10FFFF }, { 'a', 0xE000 } },
        { "Assigned", { 'a', 0xD800, 0xE000, 0x20000 }, { 0x378, 0x10FFFF } },
        { "Alphabetic", { 'a', 0x345, 0x2160, 0x4E2D, 0x20000 }, { '1', '_', 0x301 } },
        { "Uppercase", { 'A', 0x2160, 0x1F130 }, { 'a', 0x1C5 } },
        { "Lowercase", { 'a', 0xAA, 0x2170, 0x10428 }, { 'A' } },
        { "White_Space", { ' ', '\t', 0x85, 0x3000 }, { 0x200B, 0xFEFF } },
        { "Noncharacter_Code_Point", { 0xFDD0, 0xFDEF, 0xFFFE, 0x1FFFF, 0x10FFFF }, { 0xFDCF, 0xFFFD, 0x378 } },
        { "Default_Ignorable_Code_Point", { 0xAD, 0x200B, 0xE0000, 0xE0FFF }, { ' ', 0xE1000 } },
        { "ID_Start", { 'a', 0x37A, 0x2118, 0x4E2D, 0x20000 }, { '1', '_', 0xB7, 0x301 } },
        { "ID_Continue", { 'a', '1', '_', 0xB7, 0x301, 0x37A, 0xE0100 }, { '-', ' ', '$' } },
        { "XID_Start", { 'a', 0x2118, 0x4E2D, 0x20000 }, { '1', '_', 0xB7, 0x37A } },
        { "XID_Continue", { 'a', '1', '_', 0xB7, 0x301, 0xE0100 }, { '-', ' ', 0x37A } },
        { "sc=Greek", { 0x391, 0x3B1, 0x1F00, 0x1D200 }, { 'a', 0x342, 0x385 } },
        { "scx=Greek", { 0x391, 0x3B1, 0x342, 0x1D200 }, { 'a', 0x30A } },
        { "sc=Inherited", { 0x301, 0x342 }, { 'a' } },
        { "scx=Inherited", { 0x20D0 }, { 0x342 } },        // the extensions replace the script
        { "sc=Common", { ' ', 0x3001, 0x1F600 }, { 'a' } },
        { "scx=Common", { ' ', 0x1F600 }, { 0x3001 } },
        { "sc=Han", { 0x4E2D, 0x20000 }, { 0x3042 } },
        { "sc=Unknown", { 0x378, 0xD800, 0xE000, 0x10FFFF }, { 'a', 0x20000 } },
    };
    for (const auto& c : cases)
    {
        auto* set = setOf(c.text);
        for (long member : c.members)
            EXPECT_TRUE(SetTestHelpers::isMember(set, member)) << c.text << " " << std::hex << member;
        for (long other : c.others)
            EXPECT_FALSE(SetTestHelpers::isMember(set, other)) << c.text << " " << std::hex << other;
    }
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Errors

namespace
{
    const std::string unicodeVersion = UnicodeData::version;

    std::vector<std::string> errorsOf(const std::string& expression)
    {
        LexerGenerator generator("test", true);
        try
        {
            generator.addExpression(expression, "e");
        }
        catch (const NanoLexerException& e)
        {
            return e.getMessages();
        }
        return {};
    }

    std::vector<std::string> error(const std::string& message, int row = 2)
    {
        return { message + " at row " + std::to_string(row) + " in expression 'e'" };
    }
}

TEST(UnicodePropertyErrorTest, Syntax) {
    ASSERT_EQ(error("Invalid Unicode property class (\\p{...} expected)"), errorsOf("a\\p"));
    ASSERT_EQ(error("Invalid Unicode property class (\\P{...} expected)"), errorsOf("a\\P"));
    ASSERT_EQ(error("Invalid Unicode property class (\\p{...} expected)"), errorsOf("a\\pL"));
    ASSERT_EQ(error("Invalid Unicode property class (\\p{...} expected)"), errorsOf("a\\p{}"));
    ASSERT_EQ(error("Invalid Unicode property class (\\P{...} expected)"), errorsOf("a\\P{ }"));
    ASSERT_EQ(error("Unterminated Unicode property class ('}' expected after '\\p{')"), errorsOf("a\\p{Lu"));
    ASSERT_EQ(error("Unterminated Unicode property class ('}' expected after '\\P{')"), errorsOf("a\\P{"));
    ASSERT_EQ(error("Invalid Unicode property class (\\p{...} expected)"), errorsOf("[\\p]"));
}

TEST(UnicodePropertyErrorTest, UnknownNames) {
    ASSERT_EQ(error("Unknown or unsupported Unicode property 'Foo'"), errorsOf("a\\p{Foo}"));
    ASSERT_EQ(error("Unknown or unsupported Unicode property 'Foo'", 3), errorsOf("a[\\P{Foo}b]"));
    ASSERT_EQ(error("Unterminated Unicode property class ('}' expected after '\\p{')", 3), errorsOf("a[\\p{L]"));
    ASSERT_EQ(error("Unknown or unsupported Unicode property 'Block'"), errorsOf("a\\p{Block=Basic_Latin}"));
    ASSERT_EQ(error("Unknown or unsupported Unicode property 'Age'"), errorsOf("a\\p{Age=6.0}"));
    ASSERT_EQ(error("Unknown value 'Foo' of the Unicode property 'gc' (Unicode " + unicodeVersion + ")"), errorsOf("a\\p{gc=Foo}"));
    ASSERT_EQ(error("Unknown value 'Lu' of the Unicode property 'Script' (Unicode " + unicodeVersion + ")"), errorsOf("a\\p{ Script = Lu }"));
    ASSERT_EQ(error("Unknown value '' of the Unicode property 'scx' (Unicode " + unicodeVersion + ")"), errorsOf("a\\p{scx=}"));
}

TEST(UnicodePropertyErrorTest, MisplacedValues) {
    ASSERT_EQ(error("Script 'Greek' without its property (write \\p{sc=Greek} for Script or \\p{scx=Greek} for Script_Extensions)"), errorsOf("a\\p{Greek}"));
    ASSERT_EQ(error("Unicode property 'Alphabetic' takes no value"), errorsOf("a\\p{Alphabetic=Yes}"));
    ASSERT_EQ(error("Unicode property 'Any' takes no value"), errorsOf("a\\p{Any=Yes}"));
    ASSERT_EQ(error("Unicode property 'Lu' takes no value"), errorsOf("a\\p{Lu=Yes}"));
    ASSERT_EQ(error("Unicode property 'Script' expects a value (\\p{Script=...})"), errorsOf("a\\p{Script}"));
}

TEST(UnicodePropertyErrorTest, BetweenQuotes) {
    for (const std::string escape : { "\\p{L}", "\\P{L}", "\\p", "\\P", "\\p{L" })
        ASSERT_EQ(error("Class escape '" + escape + "' between quotes (write '\\" + escape + "' for the text, or move the class out of the quotes)"),
            errorsOf("\"" + escape + "\"")) << escape;
}

TEST(UnicodePropertyErrorTest, InDescription) {
    // each error at the line of its rule; a blank between the braces does not end the pattern
    ASSERT_EQ((std::vector<std::string>{
            "test.nl(2): Invalid Unicode property class (\\p{...} expected) at row 1",
            "test.nl(3): Invalid Unicode property class (\\p{...} expected) at row 1",
            "test.nl(4): Unknown or unsupported Unicode property 'Foo Bar' at row 1",
            "test.nl(5): Unknown value 'Foo' of the Unicode property 'gc' (Unicode " + unicodeVersion + ") at row 1",
            "test.nl(6): Script 'Greek' without its property (write \\p{sc=Greek} for Script or \\p{scx=Greek} for Script_Extensions) at row 1",
            "test.nl(7): Unicode property 'Alphabetic' takes no value at row 1",
            "test.nl(8): Class escape '\\p{L}' between quotes (write '\\\\p{L}' for the text, or move the class out of the quotes) at row 2",
            "test.nl(9): Unterminated Unicode property class ('}' expected after '\\p{') at row 1",
            "test.nl(10): Unknown or unsupported Unicode property 'Block' at row 1",
            "test.nl(11): Unterminated Unicode property class ('}' expected after '\\p{') at row 1",
            "test.nl(12): Unterminated Unicode property class ('}' expected after '\\p{') at row 1",
            "test.nl(13): Unterminated Unicode property class ('}' expected after '\\p{') at row 1",
            "test.nl(14): Unterminated Unicode property class ('}' expected after '\\p{') at row 1" }),
        readDescription("%%\n\\p\n\\p{}\n\\p{Foo Bar}\n\\p{gc = Foo} %name x\n\\p{Greek}\n\\p{Alphabetic=Y}\n\"\\p{L}\"\n\\p{Lu\n\\p{Block=ASCII}\n\\p{Lu  { return; }\n"
                        "\\p{uppercase letter\n\\p{uppercase letter  %name y\n\\p{uppercase letter  { return;\n }\n", "test.nl").errors);
}

// {L} after \p is not the macro L.
TEST(UnicodePropertyTest, DescriptionMatchesHandBuiltGenerator) {
    LexerGenerator handBuilt("test");
    handBuilt.addMacro("[0-9]", "L");
    handBuilt.addExpression("\\p{L}{L}", "x");
    handBuilt.addExpression("[\\p{gc = Zs}_]", "y");
    handBuilt.generateLexer();

    auto description = readDescription("L [0-9]\n%%\n\\p{L}{L} %name x\n[\\p{gc = Zs}_] %name y\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    description.generator->generateLexer();
    ASSERT_EQ(handBuilt.getDebugString(), description.generator->getDebugString());
    ASSERT_EQ(std::string::npos, handBuilt.getDebugString().find("accept 3"));
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Generated lexers

namespace
{
    // The name and the match of each lexeme.
    template <typename Lexer, typename String>
    std::vector<std::pair<std::string, String>> lexAll(const String& text)
    {
        Lexer lexer(text);
        std::vector<std::pair<std::string, String>> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer::Lexeme::eof_; lex = lexer.lex())
            lexemes.emplace_back(lexer.getLexemeName(lex), String(lexer.getMatchString()));
        return lexemes;
    }
}

// Identifiers: Latin with accents, Greek, CJK, U+20000 (supplementary plane), a decomposed é, U+00B7 inside. At the
// start, U+00B7 and a digit are not XID_Start.
TEST(UnicodeIdentifierTest, CodePoints) {
    using Tokens = std::vector<std::pair<std::string, std::u32string>>;
    ASSERT_EQ((Tokens{ { "identifier", U"\u00E9t\u00E9_1" }, { "blank", U" " }, { "identifier", U"\u03B1\u03B2" }, { "blank", U"\u3000" },
                       { "identifier", U"\u4E2D\u6587" }, { "blank", U" " }, { "identifier", U"\U00020000x" }, { "blank", U" " },
                       { "identifier", U"e\u0301" }, { "blank", U" " }, { "identifier", U"l\u00B7l" }, { "blank", U"\n" },
                       { "unknown", U"\u00B7" }, { "identifier", U"l" }, { "blank", U" " }, { "number", U"1\u0663" }, { "identifier", U"a" } }),
        (lexAll<NlUnicodeIdentifierLexer<std::u32string>>(std::u32string(
            U"\u00E9t\u00E9_1 \u03B1\u03B2\u3000\u4E2D\u6587 \U00020000x e\u0301 l\u00B7l\n\u00B7l 1\u0663a"))));
}

TEST(UnicodeIdentifierTest, Utf8) {
    using Lexer = NlUnicodeIdentifierLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("\xC3\xA9t\xC3\xA9_1 \xCE\xB1\xCE\xB2 \xE4\xB8\xAD\xE6\x96\x87 \xF0\xA0\x80\x80x \xC2\xB7l 1a", {
        {L::identifier_, "\xC3\xA9t\xC3\xA9_1"}, {L::blank_, " "}, {L::identifier_, "\xCE\xB1\xCE\xB2"}, {L::blank_, " "},
        {L::identifier_, "\xE4\xB8\xAD\xE6\x96\x87"}, {L::blank_, " "}, {L::identifier_, "\xF0\xA0\x80\x80x"}, {L::blank_, " "},
        {L::unknown_, "\xC2\xB7"}, {L::identifier_, "l"}, {L::blank_, " "}, {L::number_, "1"}, {L::identifier_, "a"} });
}

// Keywords before a Unicode identifier rule: the same lexemes with and without the keyword tables.
TEST(UnicodeIdentifierTest, KeywordsWithAndWithoutTable) {
    std::u32string text;
    std::vector<std::pair<std::string, std::u32string>> expected;
    auto add = [&](const std::string& name, const std::u32string& match) {
        text += match + U" ";
        expected.emplace_back(name, match);
        expected.emplace_back("blank", U" ");
    };
    for (const std::string keyword : KeywordLexers::unicodeKeywords)
    {
        const std::u32string word(keyword.begin(), keyword.end());
        add(keyword, word);
        add("id", word + U"\u00E9");
        add("id", U"\u00E9" + word);
        add("id", word.substr(0, word.size() - 1) + U"\U00020000");
    }
    ASSERT_EQ(expected, (lexAll<KwUnicodeLexer<std::u32string>>(text)));
    ASSERT_EQ(expected, (lexAll<KwUnicodeTableLexer<std::u32string>>(text)));
    const std::string utf8 = "if if\xC3\xA9 \xC3\xA9if while whil\xF0\xA0\x80\x80";
    ASSERT_EQ((lexAll<KwUnicodeLexer<std::string>>(utf8)), (lexAll<KwUnicodeTableLexer<std::string>>(utf8)));
}

TEST(UnicodeIdentifierTest, KeywordsAreInTheTable) {
    LexerGenerator generator("test", true);
    generator.setKeywordsTable(true);
    KeywordLexers::defineKwUnicode(generator);
    generator.generateLexer();
    ASSERT_NE(std::string::npos, generator.getDebugString().find("keywords(31):break->1,"));
    ASSERT_TRUE(generator.getInfos().empty());
}
