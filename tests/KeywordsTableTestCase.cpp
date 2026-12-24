#include <gtest/gtest.h>
#include <CppLexer.h>
#include <CppKwLexer.h>
#include <KwMixLexer.h>
#include <KwMixTableLexer.h>
#include <KwActionsLexer.h>
#include <KwActionsTableLexer.h>
#include "../include/NanoLexer.h"
#include "DescriptionReader.h"
#include "../testgen/keywordLexerDefinitions.h"
#include <algorithm>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace NanoLexer;

// Keyword tables (setKeywordsTable(), %keywords_table): a rule matching a single text, also matched by a rule after it
// (its host rule), leaves the automaton and is found by a lookup of the host's match. See GLOSSARY.md: Keyword, Host rule.

namespace
{
    struct Rule
    {
        std::string expression;
        std::string name;
        std::string pushedContext;  // empty: no push
    };

    struct Generated
    {
        std::string debug;                  // getDebugString()
        std::vector<std::string> infos;     // "<rule name>: <message>"
    };

    // Builds a lexer from the main-context rules, then 'more' (other contexts...), with or without keyword tables.
    Generated generate(const std::vector<Rule>& rules, bool table = true, const std::function<void(LexerGenerator&)>& more = {})
    {
        LexerGenerator generator("test", true);
        generator.setKeywordsTable(table);
        for (const auto& rule : rules)
        {
            auto* expression = generator.addExpression(rule.expression, rule.name);
            if (!rule.pushedContext.empty())
                expression->setPushContext(rule.pushedContext);
        }
        if (more)
            more(generator);
        generator.generateLexer();
        Generated generated{ generator.getDebugString(), {} };
        for (const auto& info : generator.getInfos())
            generated.infos.push_back(info.ruleName + ": " + info.message);
        return generated;
    }

    // A context Ctx that a rule can push.
    void addContextCtx(LexerGenerator& generator)
    {
        generator.newContext("Ctx");
        generator.addExpression("\\)")->setPopAction();
    }

    // The lines of the keyword tables of a debug string, and the other lines (the states).
    std::string keywordLines(const std::string& debug, bool keywords = true)
    {
        std::istringstream lines(debug);
        std::string result;
        for (std::string line; std::getline(lines, line); )
            if (line.starts_with("keywords(") == keywords)
                result += line + "\n";
        return result;
    }
    std::string stateLines(const std::string& debug) { return keywordLines(debug, false); }

    int countLines(const std::string& text)
    {
        return (int)std::count(text.begin(), text.end(), '\n');
    }

    const std::string notFolded = " stays in the automaton, not in a keyword table: ";
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Folded

// The keywords leave the automaton: only the states of the host rule remain, and its table lists them.
TEST(KeywordsTableTest, KeywordsAreFoldedIntoTheirHostRule) {
    auto generated = generate({ { "if" }, { "while" }, { "[a-z]+", "id" } });
    ASSERT_EQ("s0:['a'-'z']->s1;\ns1:['a'-'z']->s1;else->accept 3;\nkeywords(3):if->1,while->2;\n", generated.debug);
    ASSERT_TRUE(generated.infos.empty());
}

// Off by default, and off: the keywords keep their states, no table.
TEST(KeywordsTableTest, OffByDefault) {
    std::string withDefault;
    {
        LexerGenerator generator("test");
        generator.addExpression("if");
        generator.addExpression("[a-z]+", "id");
        generator.generateLexer();
        withDefault = generator.getDebugString();
        ASSERT_FALSE(generator.hasKeywordsTable());
    }
    auto off = generate({ { "if" }, { "[a-z]+", "id" } }, false);
    ASSERT_EQ(off.debug, withDefault);
    ASSERT_EQ("", keywordLines(off.debug));
    ASSERT_NE(std::string::npos, off.debug.find("accept 1"));
    ASSERT_TRUE(off.infos.empty());
}

// A single text, however written; with digits and '_'.
TEST(KeywordsTableTest, KeywordSpellings) {
    auto generated = generate({ { "\"if\"", "quoted" }, { "w(hile)", "grouped" }, { "[d]o", "bracketed" }, { "char16_t", "char16" }, { "[a-z_0-9]+", "id" } });
    ASSERT_EQ("keywords(5):if->1,while->2,do->3,char16_t->4;\n", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// A keyword with an action is folded: its action runs once the table has found it.
TEST(KeywordsTableTest, KeywordWithActionIsFolded) {
    auto generated = generate({ { "if" }, { "[a-z]+", "id" } }, true, [](LexerGenerator& generator) {
        generator.getExpression("if")->addOnMatchCode("return Lexeme::if_;");
    });
    ASSERT_EQ("keywords(2):if->1;\n", keywordLines(generated.debug));
}

// A rule written with a group (?i:...) matches several texts: it stays in the automaton, with a message when a later rule
// matches its text as written.
TEST(KeywordsTableTest, CaseInsensitiveKeywordIsNotFolded) {
    const std::string message = notFolded + "it is case-insensitive";
    auto generated = generate({ { "(?i:if)" }, { "e(?i:nd)", "end" }, { "do" }, { "[a-z]+", "id" } });
    ASSERT_EQ("keywords(4):do->3;\n", keywordLines(generated.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + message, "end: rule 'end'" + message }), generated.infos);
    // the text as written, in upper case
    ASSERT_EQ(1u, generate({ { "(?i:IF)" }, { "[A-Z]+", "id" } }).infos.size());
    // no later rule matches it, or a rule before does
    ASSERT_TRUE(generate({ { "(?i:IF)" }, { "[a-z]+", "id" } }).infos.empty());
    ASSERT_TRUE(generate({ { "[a-z]+", "id" }, { "(?i:if)" }, { "\\w+", "word" } }).infos.empty());
    // written by hand: not a keyword
    ASSERT_TRUE(generate({ { "[iI][fF]", "if" }, { "[a-z]+", "id" } }).infos.empty());
}

// No character of the group has a case: a single text.
TEST(KeywordsTableTest, GroupMatchingASingleTextIsFolded) {
    auto generated = generate({ { "(?i:123)", "n" }, { "[0-9]+", "digits" } });
    ASSERT_EQ("keywords(2):123->1;\n", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// A case-insensitive rule may be a host rule.
TEST(KeywordsTableTest, CaseInsensitiveHostRule) {
    ASSERT_EQ("keywords(2):if->1;\n", keywordLines(generate({ { "if" }, { "(?i:if|do)", "any" } }).debug));
}

// Each host rule has its own table.
TEST(KeywordsTableTest, SeveralHostRules) {
    auto generated = generate({ { "if" }, { "END" }, { "[a-z]+", "lower" }, { "while" }, { "[A-Z]+", "upper" }, { "BEGIN" } });
    // while and BEGIN come after their host, which wins on their text: they are never accepted and are left alone
    ASSERT_EQ("keywords(3):if->1;\nkeywords(5):END->2;\n", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// The host rule is the first rule after the keyword matching its text, even when another one after it would too.
TEST(KeywordsTableTest, HostIsTheFirstRuleMatchingTheText) {
    auto generated = generate({ { "if" }, { "i[a-z]", "twoLetters" }, { "[a-z]+", "id" } });
    ASSERT_EQ("keywords(2):if->1;\n", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// A rule r$ never matches the text alone (it wins by a longer match, with or without the keyword): it is not the host.
TEST(KeywordsTableTest, LineEndRuleIsTransparent) {
    auto generated = generate({ { "if" }, { "[a-z]+$", "idAtLineEnd" }, { "[a-z]+", "id" } });
    ASSERT_EQ("keywords(3):if->1;\n", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// A trailing context making a longer match (if/x matches "ifx") does not matter.
TEST(KeywordsTableTest, LongerTrailingContextIsTransparent) {
    auto generated = generate({ { "if" }, { "if/x", "ifx" }, { "[a-z]+", "id" } });
    ASSERT_EQ("keywords(3):if->1;\n", keywordLines(generated.debug));
    // if/x matches the single text "ifx", which [a-z]+ also matches: it stays, being a trailing context
    ASSERT_EQ((std::vector<std::string>{ "ifx: rule 'ifx'" + notFolded + "it has a trailing context" }), generated.infos);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Not folded, with an information message

TEST(KeywordsTableTest, KeywordWithPushIsNotFolded) {
    auto generated = generate({ { "if", "", "Ctx" }, { "[a-z\\(]+", "id" } }, true, addContextCtx);
    ASSERT_EQ("", keywordLines(generated.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + notFolded + "it has a push" }), generated.infos);
}

TEST(KeywordsTableTest, KeywordWithTrailingContextIsNotFolded) {
    auto generated = generate({ { "if/\\(", "ifCall" }, { "[a-z\\(]+", "id" } });
    ASSERT_EQ("", keywordLines(generated.debug));
    ASSERT_EQ((std::vector<std::string>{ "ifCall: rule 'ifCall'" + notFolded + "it has a trailing context" }), generated.infos);
}

TEST(KeywordsTableTest, KeywordWithAnchorIsNotFolded) {
    auto atStart = generate({ { "^if", "ifAtStart" }, { "[a-z]+", "id" } });
    ASSERT_EQ("", keywordLines(atStart.debug));
    ASSERT_EQ((std::vector<std::string>{ "ifAtStart: rule 'ifAtStart'" + notFolded + "it has a beginning-of-line anchor" }), atStart.infos);
    auto atEnd = generate({ { "if$", "ifAtEnd" }, { "[a-z]+", "id" } });
    ASSERT_EQ("", keywordLines(atEnd.debug));
    ASSERT_EQ((std::vector<std::string>{ "ifAtEnd: rule 'ifAtEnd'" + notFolded + "it has an end-of-line anchor" }), atEnd.infos);
}

// Only printable ASCII: a non-ASCII character depends on the encoding, a control character may be a line end.
TEST(KeywordsTableTest, KeywordOutsidePrintableAsciiIsNotFolded) {
    for (const auto& [keyword, host] : std::vector<std::pair<std::string, std::string>>{
            { "\xC3\xA9t\xC3\xA9", "[a-z\xC3\xA9]+" }, { "a\\nb", "[a-z\\n]+" }, { "a\\rb", "[a-z\\r]+" }, { "a\\tb", "[a-z\\t]+" } })
    {
        auto generated = generate({ { keyword, "keyword" }, { host, "id" } });
        ASSERT_EQ("", keywordLines(generated.debug)) << keyword;
        ASSERT_EQ((std::vector<std::string>{ "keyword: rule 'keyword'" + notFolded + "its text has a character outside printable ASCII" }), generated.infos) << keyword;
    }
}

// The rule that would match the text without the keyword cannot be its host: the keyword stays.
TEST(KeywordsTableTest, InterceptingRuleIsNotAHost) {
    auto trailing = generate({ { "if" }, { "i/f", "iBeforeF" }, { "[a-z]+", "id" } });
    ASSERT_EQ("", keywordLines(trailing.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + notFolded + "the rule 'iBeforeF', which would match its text without it, has a trailing context" }), trailing.infos);
    auto atStart = generate({ { "if" }, { "^i[a-z]", "twoLettersAtStart" }, { "[a-z]+", "id" } });
    ASSERT_EQ("", keywordLines(atStart.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + notFolded + "the rule 'twoLettersAtStart', which would match its text without it, has a beginning-of-line anchor" }), atStart.infos);
}

TEST(KeywordsTableTest, HostWithPushOrAnchorIsNotAHost) {
    auto push = generate({ { "if" }, { "[a-z]+", "id", "Ctx" } }, true, addContextCtx);
    ASSERT_EQ("", keywordLines(push.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + notFolded + "the rule 'id', which would match its text without it, has a push" }), push.infos);
    auto atStart = generate({ { "if" }, { "^[a-z]+", "idAtStart" } });
    ASSERT_EQ("", keywordLines(atStart.debug));
    ASSERT_EQ((std::vector<std::string>{ "if: rule 'if'" + notFolded + "the rule 'idAtStart', which would match its text without it, has a beginning-of-line anchor" }), atStart.infos);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Not keywords: no table, no information message

// A rule before the keyword matches its text: the keyword is never accepted, a table changes nothing.
TEST(KeywordsTableTest, KeywordAfterARuleMatchingItIsLeftAlone) {
    auto generated = generate({ { "[a-z]+", "id" }, { "if" } });
    ASSERT_EQ("", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
    // the same keyword twice: the first one is folded into the second, which is left alone
    auto twice = generate({ { "if" }, { "\"if\"", "ifAgain" }, { "[a-z]+", "id" } });
    ASSERT_EQ("keywords(2):if->1;\n", keywordLines(twice.debug));
    ASSERT_TRUE(twice.infos.empty());
}

// No rule after it matches its text (an operator): not a keyword.
TEST(KeywordsTableTest, TextMatchedByNoOtherRuleIsNotAKeyword) {
    auto generated = generate({ { "\"+=\"", "plusAssign" }, { "[a-z]+", "id" } });
    ASSERT_EQ("", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

// The rules of a pushed context are never folded nor hosts.
TEST(KeywordsTableTest, PushedContextIsNotFolded) {
    auto generated = generate({ { "\\(", "open", "Ctx" } }, true, [](LexerGenerator& generator) {
        generator.newContext("Ctx");
        generator.addExpression("if");
        generator.addExpression("[a-z]+");
        generator.addExpression("\\)")->setPopAction();
    });
    ASSERT_EQ("", keywordLines(generated.debug));
    ASSERT_TRUE(generated.infos.empty());
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Description files

// %keywords_table turns the tables on, as setKeywordsTable(true).
TEST(KeywordsTableTest, DirectiveMatchesHandBuiltGenerator) {
    LexerGenerator handBuilt("test");
    handBuilt.setKeywordsTable(true);
    handBuilt.addExpression("if");
    handBuilt.addExpression("[a-z]+", "id");
    handBuilt.generateLexer();

    auto description = readDescription("%keywords_table\n%%\nif\n[a-z]+ %name id\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_TRUE(description.generator->hasKeywordsTable());
    description.generator->generateLexer();
    ASSERT_EQ(handBuilt.getDebugString(), description.generator->getDebugString());
    ASSERT_EQ("keywords(2):if->1;\n", keywordLines(description.generator->getDebugString()));
}

TEST(KeywordsTableTest, DirectiveErrors) {
    ASSERT_EQ((std::vector<std::string>{ "test.nl(2): duplicate %keywords_table, already declared at line 1" }),
              readDescription("%keywords_table\n%keywords_table\n%%\nif\n", "test.nl").errors);
    ASSERT_EQ((std::vector<std::string>{ "test.nl(1): %keywords_table takes no argument" }),
              readDescription("%keywords_table on\n%%\nif\n", "test.nl").errors);
}

// The line of each main-context rule, for the information messages of generateLexer().
TEST(KeywordsTableTest, DescriptionGivesTheLinesOfTheRules) {
    auto description = readDescription("%keywords_table\n%%\nif %push C\n[a-z\\(]+ %name id\n%context C\n\\) %pop\n", "test.nl");
    ASSERT_TRUE(description.errors.empty()) << description.errors.front();
    ASSERT_EQ((std::map<std::string, int>{ { "if", 3 }, { "id", 4 } }), description.ruleLines);
    description.generator->generateLexer();
    ASSERT_EQ(1u, description.generator->getInfos().size());
    ASSERT_EQ("if", description.generator->getInfos().front().ruleName);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Generated lexers: the same lexemes with and without the tables

namespace
{
    // Each lexeme of the whole text, as its name and its match string.
    template <typename Lexer, typename String>
    std::vector<std::pair<std::string, String>> lexAll(const String& text, typename Lexer::Options options = {})
    {
        Lexer lexer(text, options);
        std::vector<std::pair<std::string, String>> lexemes;
        for (auto lex = lexer.lex(); lex != Lexer::Lexeme::eof_; lex = lexer.lex())
            lexemes.emplace_back(lexer.getLexemeName(lex), String(lexer.getMatchString()));
        return lexemes;
    }

    // Options with the line end CrLf or none.
    template <typename Lexer>
    typename Lexer::Options crlfOptions(bool crlf, bool codeUnits)
    {
        return { crlf ? Lexer::LineEnds::CrLf : Lexer::LineEnds::None, codeUnits };
    }

    template <typename Lexer, typename TableLexer, typename String>
    void checkSameLexemes(const String& text, typename Lexer::Options options = {})
    {
        typename TableLexer::Options tableOptions{ typename TableLexer::LineEnds((unsigned)options.lineEnds), options.codeUnits };
        auto expected = lexAll<Lexer>(text, options);
        ASSERT_EQ(expected, lexAll<TableLexer>(text, tableOptions));
    }

    const std::vector<std::string> mixTexts = {
        "if while char16_t END",
        "i ifx iff whil whiles char16_t1 char16 ENDS EN",   // prefixes and extensions of keywords
        "if+=x while+ END+=",                               // next to operators
        "if.. while... if...",                              // rollback to the keyword
        "if\nwhile\r\nEND\n",                               // before a line end: the rule r$ wins
        "ifx if",                                           // if/x, then a keyword at the end of the input
        "if",
    };
}

TEST(KeywordsTableTest, MixLexerGivesTheSameLexemes) {
    ASSERT_EQ((std::vector<std::pair<std::string, std::string>>{ { "if", "if" }, { "blank", " " }, { "ifx", "if" }, { "id", "x" }, { "plus", "+" } }),
              (lexAll<KwMixTableLexer<std::string>>(std::string("if ifx+"))));
    for (const auto& text : mixTexts)
    {
        SCOPED_TRACE(text);
        checkSameLexemes<KwMixLexer<std::string>, KwMixTableLexer<std::string>>(text);
        checkSameLexemes<KwMixLexer<std::string>, KwMixTableLexer<std::string>>(text, { .lineEnds = KwMixLexer<std::string>::LineEnds::CrLf });
        checkSameLexemes<KwMixLexer<std::string>, KwMixTableLexer<std::string>>(text, { .codeUnits = true });
    }
}

// The keys of the tables have the code units of CharT.
TEST(KeywordsTableTest, MixLexerGivesTheSameLexemesWithWideCharacters) {
    for (const auto& narrow : mixTexts)
    {
        SCOPED_TRACE(narrow);
        std::u16string u16(narrow.begin(), narrow.end());
        std::wstring wide(narrow.begin(), narrow.end());
        std::u32string u32(narrow.begin(), narrow.end());
        for (bool crlf : { false, true })
            for (bool codeUnits : { false, true })
            {
                checkSameLexemes<KwMixLexer<std::u16string>, KwMixTableLexer<std::u16string>>(u16, crlfOptions<KwMixLexer<std::u16string>>(crlf, codeUnits));
                checkSameLexemes<KwMixLexer<std::wstring>, KwMixTableLexer<std::wstring>>(wide, crlfOptions<KwMixLexer<std::wstring>>(crlf, codeUnits));
                checkSameLexemes<KwMixLexer<std::u32string>, KwMixTableLexer<std::u32string>>(u32, crlfOptions<KwMixLexer<std::u32string>>(crlf, codeUnits));
            }
    }
}

// The rules of KwMix and KwActions (testgen/keywordLexerDefinitions.h), with keyword tables: their keywords are
// folded, so the tests of the generated lexers below exercise the tables.
TEST(KeywordsTableTest, GeneratedTestLexersFoldTheirKeywords) {
    auto debugOf = [](void (*define)(LexerGenerator&)) {
        LexerGenerator generator("test", true);
        generator.setKeywordsTable(true);
        define(generator);
        generator.generateLexer();
        return generator.getDebugString();
    };
    ASSERT_EQ("keywords(9):if->1,while->2,char16_t->3;\nkeywords(10):END->4;\n", keywordLines(debugOf(KeywordLexers::defineKwMix)));
    ASSERT_EQ("keywords(5):do->1,done->2,peek->3,skip->4;\n", keywordLines(debugOf(KeywordLexers::defineKwActions)));
}

namespace
{
    using Actions = KwActionsLexer<std::string>;
    using ActionsTable = KwActionsTableLexer<std::string>;

    // The lexemes of the whole text with the keyword tables, checked against the lexer without them, and the log of
    // the actions run, checked against it too.
    std::vector<std::pair<std::string, std::string>> lexActions(const std::string& text, std::string& log)
    {
        auto lexemes = lexAll<ActionsTable>(text);
        EXPECT_EQ(lexAll<Actions>(text), lexemes);
        ActionsTable tableLexer(text);
        while (tableLexer.lex() != ActionsTable::Lexeme::eof_) {}
        Actions lexer(text);
        while (lexer.lex() != Actions::Lexeme::eof_) {}
        EXPECT_EQ(lexer.getLog(), tableLexer.getLog());
        log = tableLexer.getLog();
        return lexemes;
    }

    using Lexemes = std::vector<std::pair<std::string, std::string>>;
}

// A folded keyword with an action: its action runs, not the one of the host rule.
TEST(KeywordsTableTest, FoldedKeywordRunsItsOwnAction) {
    std::string log;
    ASSERT_EQ((Lexemes{ { "do", "do" } }), lexActions("do", log));
    ASSERT_EQ("do;", log);
}

// A folded keyword without action: the default action runs, not the one of the host rule.
TEST(KeywordsTableTest, FoldedKeywordWithoutActionRunsDefaultAction) {
    std::string log;
    ASSERT_EQ((Lexemes{ { "skip", "skip" } }), lexActions("skip", log));
    ASSERT_EQ("default;", log);
}

// less(2) in the action of a folded keyword: the lexeme keeps its first two positions, the rest is read again.
TEST(KeywordsTableTest, LessInFoldedKeywordAction) {
    std::string log;
    ASSERT_EQ((Lexemes{ { "done", "do" }, { "id", "ne" } }), lexActions("done", log));
    ASSERT_EQ("done;id;", log);
}

// get(), unget() and accept() in the action of a folded keyword: it reads past its match, then accepts a declared
// lexeme or gives the character back; at the end of the input, get() returns eof.
TEST(KeywordsTableTest, GetUngetAcceptInFoldedKeywordAction) {
    std::string log;
    ASSERT_EQ((Lexemes{ { "bang", "peek!" } }), lexActions("peek!", log));
    ASSERT_EQ("peek;", log);
    ASSERT_EQ((Lexemes{ { "peek", "peek" }, { "id", "x" } }), lexActions("peek x", log));
    ASSERT_EQ("peek;id;", log);
    ASSERT_EQ((Lexemes{ { "peek", "peek" } }), lexActions("peek", log));
    ASSERT_EQ("peek;", log);
}

// The action of the host rule runs for its matches that are no keyword, prefixes and extensions of keywords included.
TEST(KeywordsTableTest, HostActionRunsOnlyForIdentifiers) {
    std::string log;
    ASSERT_EQ((Lexemes{ { "id", "dot" }, { "id", "d" }, { "id", "donee" }, { "do", "do" } }), lexActions("dot d donee do", log));
    ASSERT_EQ("id;id;id;do;", log);
}

// CppKwLexer: CppLexer with keyword tables.
TEST(KeywordsTableTest, CppLexerGivesTheSameLexemes) {
    for (const std::string text : {
            "int main() { return 0; }",
            "static_cast<char16_t>(x) static_cast_ char16_t1 i in int_ ints",
            "if(a&&b)while(c)for(;;)do{}while(0);",
            "template <typename T> class A : public B { virtual ~A() noexcept; };",
            "a->*b /* comment if while */ thread_local x",
        })
    {
        SCOPED_TRACE(text);
        std::vector<std::pair<std::string, std::string>> expected, actual;
        CppLexer<std::string> lexer(text);
        for (auto lex = lexer.lex(); lex != CppLexer<std::string>::Lexeme::eof_; lex = lexer.lex())
            expected.emplace_back(lexer.getLexemeName(lex), lexer.getMatchString());
        CppKwLexer<std::string> tableLexer(text);
        for (auto lex = tableLexer.lex(); lex != CppKwLexer<std::string>::Lexeme::eof_; lex = tableLexer.lex())
            actual.emplace_back(tableLexer.getLexemeName(lex), tableLexer.getMatchString());
        ASSERT_EQ(expected, actual);
    }
}

// With the tables, the main context of the C++ lexer has the states of its rules without the keywords.
TEST(KeywordsTableTest, CppKeywordsAddNoState) {
    const std::vector<std::string> keywords = { "alignas", "continue", "friend", "register", "true", "alignof", "decltype", "goto", "reinterpret_cast", "try", "asm", "default", "if", "return", "type"
        , "delete", "inline", "short", "typeid", "bool", "do", "int", "signed", "typename", "break", "double", "long", "sizeof", "union", "case"
        , "dynamic_cast", "mutable", "static", "unsigned", "catch", "else", "namespace", "static_assert", "using", "char", "enum", "new", "static_cast", "virtual"
        , "char16_t", "explicit", "noexcept", "struct", "void", "char32_t", "export", "nullptr", "switch", "volatile", "class", "extern", "operator", "template"
        , "wchar_t", "const", "false", "private", "this", "while", "constexpr", "float", "protected", "thread_local", "const_cast", "for", "public", "throw" };
    auto build = [&](bool withKeywords, bool table) {
        std::vector<Rule> rules;
        if (withKeywords)
            for (const auto& keyword : keywords)
                rules.push_back({ keyword, keyword });
        for (const auto& op : { "\"{\"", "\"}\"", "\"(\"", "\")\"", "\";\"", "\"<\"", "\"<<\"", "\"<<=\"", "\"->\"", "\"->*\"" })
            rules.push_back({ op, "op" + std::to_string(rules.size()) });
        rules.push_back({ "[ \\t]+", "whitespace" });
        rules.push_back({ "[a-zA-Z_][a-zA-Z_0-9]*", "identifier" });
        return generate(rules, table);
    };
    auto withTable = build(true, true);
    ASSERT_TRUE(withTable.infos.empty());
    ASSERT_EQ(1, countLines(keywordLines(withTable.debug)));
    auto withoutKeywords = build(false, false);
    ASSERT_EQ(countLines(stateLines(withoutKeywords.debug)), countLines(stateLines(withTable.debug)));
    ASSERT_LT(4 * countLines(stateLines(withTable.debug)), countLines(build(true, false).debug));
}
