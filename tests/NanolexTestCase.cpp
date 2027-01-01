// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>
#include <ArithmeticLexer.h>
#include <NlArithmeticLexer.h>
#include <NlWordsLexer.h>
#include <NlActionsLexer.h>
#include <NlDefaultLexer.h>
#include <NlUserCodeLexer.h>
#include <NlTypedLexer.h>
#include <NlTypedSkipLexer.h>
#include <CommentsLexer.h>
#include <NlCommentsLexer.h>
#include <NlNestedPushLexer.h>
#include <NlFallthroughPushLexer.h>
#include <NlMainFallthroughPushLexer.h>
#include <NlNamesLexer.h>
#include <NlBackToStartLexer.h>
#include <NlAlternationLexer.h>
#include <NlNegatedClassInSetLexer.h>
#include <NlRangesLexer.h>
#include <NlRepeatedRangeLexer.h>
#include <NlRangeAfterAcceptLexer.h>
#include <NlInternalNamesLexer.h>
#include "DescriptionReader.h"
#include "checkLexemes.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>

using namespace NanoLexer;

namespace
{
    std::string readText(const std::filesystem::path& file)
    {
        std::ifstream stream(file, std::ios::binary);
        std::ostringstream text;
        text << stream.rdbuf();
        return text.str();
    }

    // Runs the nanolex CLI on 'description' (written as <dir>/<name>.nl) with the output in 'dir', and the options
    // 'before' and 'after' the input file; 'stderrText' receives what it prints on stderr. Returns its exit code.
    int runNanolex(const std::filesystem::path& dir, const std::string& name, const std::string& description, std::string& stderrText,
                   const std::string& before = "", const std::string& after = "")
    {
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        auto nlFile = dir / (name + ".nl");
        std::ofstream(nlFile, std::ios::binary) << description;
        auto errFile = dir / "stderr.txt";
        std::string command = "\"" NANOLEX_EXE "\" " + before + " \"" + nlFile.string() + "\" -o \"" + dir.string() + "\" " + after
                              + " 2> \"" + errFile.string() + "\"";
#ifdef _WIN32
        command = "\"" + command + "\"";    // cmd /c strips the outer quotes
#endif
        int status = std::system(command.c_str());
        stderrText = readText(errFile);
        return status;
    }

    // Lexes the whole text and returns each lexeme (as its enum value) with its match string.
    template <typename Lexer>
    std::vector<std::pair<int, std::string>> lexAll(const std::string& str)
    {
        std::string text(str);
        Lexer lexer(text);
        std::vector<std::pair<int, std::string>> lexemes;
        for (int lex = (int)lexer.lex(); lex != (int)Lexer::Lexeme::eof_; lex = (int)lexer.lex())
            lexemes.emplace_back(lex, lexer.getMatchString());
        return lexemes;
    }
}

// NlArithmetic.nl describes the same lexer as testgen/arithmeticLexer.cpp, rule for rule.
TEST(NanolexTest, ArithmeticLexerMatchesTestgenVersion) {
    for (const std::string text : { "0123", "0.000", "01.001", "a + b*(12.5 - c)/d", "x\t=  42 ?", "1.", "" })
    {
        auto expected = lexAll<ArithmeticLexer<std::string>>(text);
        ASSERT_FALSE(text.size() && expected.empty());
        ASSERT_EQ(expected, lexAll<NlArithmeticLexer<std::string>>(text)) << "text: " << text;
    }
}

// The quotes of the verbatim patterns of NlArithmetic.nl are escaped in getLexemeExpression().
TEST(NanolexTest, LexemeExpressionKeepsQuotesOfVerbatimPattern) {
    using Lexer = NlArithmeticLexer<std::string>;
    std::string text;
    Lexer lexer(text);
    ASSERT_STREQ("\"+\"", lexer.getLexemeExpression(Lexer::Lexeme::_lexeme_3_));
    ASSERT_STREQ("\")\"", lexer.getLexemeExpression(Lexer::Lexeme::_lexeme_8_));
    ASSERT_STREQ("[a-zA-Z]+", lexer.getLexemeExpression(Lexer::Lexeme::_lexeme_1_));
}

// NlWords.nl has no %name: the lexer is named after the file.
TEST(NanolexTest, LexerNamedAfterFileBaseName) {
    using Lexer = NlWordsLexer<std::string>;
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = {
        {Lexer::Lexeme::_lexeme_1_, "ab"}, {Lexer::Lexeme::_lexeme_2_, " "}, {Lexer::Lexeme::_lexeme_1_, "cd"} };
    checkLexemes<Lexer, Lexer::Lexeme>("ab cd", expectedLexemes);
}

// NlActions.nl: the blank rule has an action without return, the number rule returns only for non-zero numbers.
TEST(NanolexTest, LexemesWithNonReturningActionAreIgnored) {
    using Lexer = NlActionsLexer<std::string>;
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = {
        {Lexer::Lexeme::_lexeme_2_, "ab"}, {Lexer::Lexeme::_lexeme_3_, "12"}, {Lexer::Lexeme::_lexeme_2_, "cd"} };
    checkLexemes<Lexer, Lexer::Lexeme>("  ab 12\t0 \r\ncd\n", expectedLexemes);
    checkLexemes<Lexer, Lexer::Lexeme>(" \n0  ", {});
}

// NlDefault.nl: the action-less word rule runs %default, which ignores "skip"; the number rule has its own action.
TEST(NanolexTest, ActionLessRulesRunDefaultAction) {
    using Lexer = NlDefaultLexer<std::string>;
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = {
        {Lexer::Lexeme::_lexeme_1_, "abc"}, {Lexer::Lexeme::_lexeme_2_, "12"}, {Lexer::Lexeme::_lexeme_1_, "skipped"} };
    checkLexemes<Lexer, Lexer::Lexeme>("abc skip 12 skipped skip", expectedLexemes);
}

// NlUserCode.nl: NlUserCodeWord is declared in %{ %}; the fields and getLine() come from the user code section and
// are updated by the actions.
TEST(NanolexTest, PrologueAndUserCodeAreUsableByActions) {
    using Lexer = NlUserCodeLexer<std::string>;
    std::string text("ab cd\n\nef");
    Lexer lexer(text);
    while (lexer.lex() != Lexer::Lexeme::eof_)
        ;
    ASSERT_EQ(3, lexer.getLine());
    ASSERT_EQ(3u, lexer.getWords().size());
    ASSERT_EQ("cd", lexer.getWords()[1].text);
    ASSERT_EQ(1, lexer.getWords()[1].line);
    ASSERT_EQ("ef", lexer.getWords()[2].text);
    ASSERT_EQ(3, lexer.getWords()[2].line);
}

// NlTyped.nl: lex() returns NlTypedToken, declared in %{ %}; the blank rule runs the non-returning %default.
TEST(NanolexTest, TypedLexerReturnsTokensEofAndUnknown) {
    std::string text("ab 12 ?! cd\n");
    NlTypedLexer<std::string> lexer(text);
    std::vector<std::pair<NlTypedKind, std::string>> expected = { {NlTypedKind::word, "ab"}, {NlTypedKind::number, "12"},
        {NlTypedKind::unknown, "?"}, {NlTypedKind::unknown, "!"}, {NlTypedKind::word, "cd"}, {NlTypedKind::end, ""} };
    for (const auto& [kind, str] : expected)
    {
        auto token = lexer.lex();
        ASSERT_EQ(kind, token.kind) << "expected: " << str;
        ASSERT_EQ(str, token.text);
    }
    ASSERT_EQ(4, lexer.getBlanks());
    // end of input never reaches the non-returning %default: lex() returns the <<EOF>> token again
    ASSERT_EQ(NlTypedKind::end, lexer.lex().kind);
    ASSERT_EQ(4, lexer.getBlanks());
}

// NlTypedSkip.nl: with %type and no <<UNKNOWN>>, unknown text is skipped.
TEST(NanolexTest, TypedLexerSkipsUnknownTextWithoutUnknownAction) {
    std::string text("ab ?? cde!");
    NlTypedSkipLexer<std::string> lexer(text);
    ASSERT_EQ(2, lexer.lex());
    ASSERT_EQ(3, lexer.lex());
    ASSERT_EQ(-1, lexer.lex());
}

// NlComments.nl describes the same lexer as testgen/cMultilineCommentLexer.cpp, rule for rule, plus a failure action in
// context Comment.
TEST(NanolexTest, CommentsLexerMatchesTestgenVersion) {
    for (const std::string text : { "/*test*/", "/*test", "a\n/* x\r\n * y **/b\n", "/* a *\n */", "/**/ /*/", "/***/ /* a **b ***/", "" })
    {
        auto expected = lexAll<CommentsLexer<std::string>>(text);
        ASSERT_FALSE(text.size() && expected.empty());
        ASSERT_EQ(expected, lexAll<NlCommentsLexer<std::string>>(text)) << "text: " << text;
    }
}

// NlComments.nl: the action of the pushing rule runs after the pop, so getMatchString() holds the whole comment.
TEST(NanolexTest, PushingRuleActionSeesTheWholeLexeme) {
    std::string text("a/* x\n y */b/**/");
    NlCommentsLexer<std::string> lexer(text);
    while (lexer.lex() != NlCommentsLexer<std::string>::Lexeme::eof_)
        ;
    ASSERT_EQ((std::vector<std::string>{ "/* x\n y */", "/**/" }), lexer.getComments());
    ASSERT_EQ(0, lexer.getFailures());
}

// NlComments.nl: <<UNKNOWN>> in %context Comment runs when the context fails to match.
TEST(NanolexTest, ContextUnknownActionRunsOnContextFailure) {
    std::string text("/* a *\n */");
    NlCommentsLexer<std::string> lexer(text);
    ASSERT_EQ(NlCommentsLexer<std::string>::Lexeme::unknown_, lexer.lex());
    ASSERT_EQ(1, lexer.getFailures());
}

// NlNestedPush.nl: the action of a pushing rule of a pushed context runs after the pushed context pops, and sees the
// text of the lexeme up to the end of the pop; the action of the %pop rule runs too.
TEST(NanolexTest, PushingRuleActionOfPushedContextRunsAfterPop) {
    using Lexer = NlNestedPushLexer<std::string>;
    std::string text("ab/* x \"cd\" y \"\" */");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::_lexeme_2_, lexer.lex());
    ASSERT_EQ(Lexer::Lexeme::_lexeme_1_, lexer.lex());
    ASSERT_EQ("/* x \"cd\" y \"\" */", lexer.getMatchString());
    ASSERT_EQ((std::vector<std::string>{ "/* x \"cd\"", "/* x \"cd\" y \"\"" }), lexer.getStrings());
    ASSERT_EQ(1, lexer.getClosed());
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}

// NlNestedPush.nl: when the pushed context fails (new line in a string), the action of the pushing rule does not run.
TEST(NanolexTest, PushingRuleActionOfPushedContextDoesNotRunOnFailure) {
    using Lexer = NlNestedPushLexer<std::string>;
    std::string text("/* \"ab\ncd\" */");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::unknown_, lexer.lex());
    ASSERT_TRUE(lexer.getStrings().empty());
    ASSERT_EQ(0, lexer.getClosed());
}

// NlFallthroughPush.nl: a pushing rule of a pushed context whose match ends on a character that continues no rule
// (the 'a' after "@") pushes its context, which reads that character.
TEST(NanolexTest, PushingRuleOfPushedContextPushesWhenItsMatchEndsOnFallthrough) {
    using Lexer = NlFallthroughPushLexer<std::string>;
    for (const std::string text : { "<@abc;>", "<@@x;>" })
    {
        std::string input(text);
        Lexer lexer(input);
        ASSERT_EQ(Lexer::Lexeme::_lexeme_1_, lexer.lex()) << "text: " << text;
        ASSERT_EQ(text, lexer.getMatchString());
        ASSERT_EQ(1, lexer.getPushes()) << "text: " << text;
        ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
    }
}

// NlFallthroughPush.nl: when the context pushed on a fallthrough fails (no ';' before '>'), the action of the pushing
// rule does not run.
TEST(NanolexTest, PushingRuleActionDoesNotRunWhenPushOnFallthroughFails) {
    using Lexer = NlFallthroughPushLexer<std::string>;
    std::string text("<@abc>");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::unknown_, lexer.lex());
    ASSERT_EQ(0, lexer.getPushes());
}

// NlMainFallthroughPush.nl: a pushing rule of the main context whose match ends on a character that continues no rule
// (the 'a' after "<<") pushes its context, which reads that character.
TEST(NanolexTest, PushingRuleOfMainContextPushesWhenItsMatchEndsOnFallthrough) {
    using Lexer = NlMainFallthroughPushLexer<std::string>;
    std::string text("<<a>");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::_lexeme_1_, lexer.lex());
    ASSERT_EQ("<<a>", lexer.getMatchString());
    ASSERT_EQ(1, lexer.getPops());
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}

// NlMainFallthroughPush.nl: a pushing rule of the main context is accepted only once its pushed context has returned
// successfully. At the end of the input ("<<"), Tag has nothing to read. In "[[y", where only "[[x" continues "[[", the
// lexer goes back to "[", but Tag cannot read the second "[": the unknown text ends there.
TEST(NanolexTest, PushingRuleOfMainContextIsNotAcceptedWithoutItsPush) {
    using Lexer = NlMainFallthroughPushLexer<std::string>;
    std::string angles("<<");
    Lexer anglesLexer(angles);
    ASSERT_EQ(Lexer::Lexeme::unknown_, anglesLexer.lex());
    ASSERT_EQ("<<", anglesLexer.getMatchString());
    ASSERT_EQ(0, anglesLexer.getPops());
    ASSERT_EQ(Lexer::Lexeme::eof_, anglesLexer.lex());

    std::string brackets("[[y");
    Lexer bracketsLexer(brackets);
    ASSERT_EQ(Lexer::Lexeme::unknown_, bracketsLexer.lex());
    ASSERT_EQ("[[", bracketsLexer.getMatchString());
    ASSERT_EQ(0, bracketsLexer.getPops());
    ASSERT_EQ(Lexer::Lexeme::_lexeme_4_, bracketsLexer.lex());
    ASSERT_EQ("y", bracketsLexer.getMatchString());
    ASSERT_EQ(Lexer::Lexeme::eof_, bracketsLexer.lex());
}

// NlMainFallthroughPush.nl: "{{" followed by 'a' ends the match of the pushing rule on a fallthrough; Tag reads "a" then
// fails at the end of the input. The lexer rolls back to the accepted "{" and the word counted by Tag is uncounted.
TEST(NanolexTest, FailedPushOnFallthroughRollsBackToPreviousAccept) {
    using Lexer = NlMainFallthroughPushLexer<std::string>;
    std::string text("{{a");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::_lexeme_6_, lexer.lex());
    ASSERT_EQ("{", lexer.getMatchString());
    ASSERT_EQ(0, lexer.getWords());
    ASSERT_EQ(Lexer::Lexeme::_lexeme_6_, lexer.lex());
    ASSERT_EQ("{", lexer.getMatchString());
    ASSERT_EQ(Lexer::Lexeme::_lexeme_4_, lexer.lex());
    ASSERT_EQ("a", lexer.getMatchString());
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
    ASSERT_EQ(0, lexer.getWords());
    ASSERT_EQ(0, lexer.getPops());
}

// NlComments.nl: the action of the new line rule of %context Comment counts the lines inside a multiline comment.
TEST(NanolexTest, CommentsLineAndRowAreTrackedThroughMultilineComment) {
    using Lexer = NlCommentsLexer<std::string>;
    std::string text("/* x\r\n y\n z */\n/**/");
    Lexer lexer(text);
    ASSERT_EQ(Lexer::Lexeme::_lexeme_2_, lexer.lex());
    ASSERT_EQ(3, lexer.getLine());
    ASSERT_EQ(6, lexer.getRow());     // after " z */"
    ASSERT_EQ(Lexer::Lexeme::_lexeme_1_, lexer.lex());
    ASSERT_EQ(Lexer::Lexeme::_lexeme_2_, lexer.lex());
    ASSERT_EQ(4, lexer.getLine());
    ASSERT_EQ(5, lexer.getRow());     // after "/**/"
    ASSERT_EQ(Lexer::Lexeme::eof_, lexer.lex());
}

// The nanolex CLI prints the warnings on stderr, still generates the lexer and exits with 0 when there is no error.
TEST(NanolexTest, CliPrintsWarningsAndSucceeds) {
    // unique folder, so that parallel runs do not collide
    auto dir = std::filesystem::temp_directory_path() / ("nanolex_cli_warning_" + std::to_string(std::random_device{}()) + "_"
                                                         + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::string stderrText;
    int status = runNanolex(dir, "NlCliWarning", "%%\na %push C\n%context C\nb %pop { return; }\n", stderrText);
    ASSERT_EQ(0, status) << stderrText;
    auto expected = (dir / "NlCliWarning.nl").string() + "(4): warning: action on a rule of %context 'C' contains 'return'; "
                    "only main-context actions return a value";
    ASSERT_NE(std::string::npos, stderrText.find(expected)) << stderrText;
    ASSERT_TRUE(std::filesystem::exists(dir / "NlCliWarningLexer.h"));
    std::filesystem::remove_all(dir);
}

namespace
{
    // unique folder, so that parallel runs do not collide
    std::filesystem::path uniqueTempDir(const std::string& prefix)
    {
        return std::filesystem::temp_directory_path() / (prefix + std::to_string(std::random_device{}()) + "_"
                                                         + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    }

    const std::string descriptionWithWarning = "%%\na %push C\n%context C\nb %pop { return; }\n";
}

// With -Werror, a warning makes nanolex print it, then a line saying that warnings are treated as errors, write no file
// and exit with 1; -Werror is accepted before and after the input file.
TEST(NanolexTest, CliWithWerrorFailsOnWarning) {
    for (bool optionFirst : { true, false })
    {
        auto dir = uniqueTempDir("nanolex_cli_werror_");
        std::string stderrText;
        int status = runNanolex(dir, "NlCliWerror", descriptionWithWarning, stderrText, optionFirst ? "-Werror" : "", optionFirst ? "" : "-Werror");
        ASSERT_EQ(1, status) << stderrText;
        stderrText.erase(std::remove(stderrText.begin(), stderrText.end(), '\r'), stderrText.end());   // stderr is in text mode
        auto nlFile = (dir / "NlCliWerror.nl").string();
        auto expected = nlFile + "(4): warning: action on a rule of %context 'C' contains 'return'; only main-context actions return a value\n"
                        + nlFile + ": warnings treated as errors (-Werror)\n";
        ASSERT_EQ(expected, stderrText);
        std::vector<std::string> files;
        for (const auto& entry : std::filesystem::directory_iterator(dir))
            files.push_back(entry.path().filename().string());
        std::sort(files.begin(), files.end());
        ASSERT_EQ((std::vector<std::string>{ "NlCliWerror.nl", "stderr.txt" }), files);     // only the files of the test
        std::filesystem::remove_all(dir);
    }
}

// With -Werror and no warning, nanolex generates the lexer as without the option.
TEST(NanolexTest, CliWithWerrorGeneratesWithoutWarning) {
    auto dir = uniqueTempDir("nanolex_cli_werror_ok_");
    std::string stderrText;
    int status = runNanolex(dir, "NlCliWerrorOk", "%%\na %push C\n%context C\nb %pop { x++; }\n", stderrText, "", "-Werror");
    ASSERT_EQ(0, status) << stderrText;
    ASSERT_EQ("", stderrText);
    ASSERT_TRUE(std::filesystem::exists(dir / "NlCliWerrorOkLexer.h"));
    std::filesystem::remove_all(dir);
}

// With -Werror and errors, the output is unchanged: no 'warnings treated as errors' line.
TEST(NanolexTest, CliWithWerrorAndErrorsReportsOnlyErrorsAndWarnings) {
    auto dir = uniqueTempDir("nanolex_cli_werror_err_");
    std::string stderrText;
    int status = runNanolex(dir, "NlCliWerrorErr", descriptionWithWarning + "c %push D\n", stderrText, "-Werror");
    ASSERT_EQ(1, status) << stderrText;
    ASSERT_NE(std::string::npos, stderrText.find("unknown context 'D' in %push")) << stderrText;
    ASSERT_NE(std::string::npos, stderrText.find("warning: action on a rule of %context 'C'")) << stderrText;
    ASSERT_EQ(std::string::npos, stderrText.find("-Werror")) << stderrText;
    std::filesystem::remove_all(dir);
}

// The usage line shows -Werror.
TEST(NanolexTest, CliUsageMentionsWerror) {
    auto dir = uniqueTempDir("nanolex_cli_usage_");
    std::string stderrText;
    int status = runNanolex(dir, "NlCliUsage", descriptionWithWarning, stderrText, "-Wbad");
    ASSERT_EQ(2, status) << stderrText;
    ASSERT_NE(std::string::npos, stderrText.find("[-Werror]")) << stderrText;
    std::filesystem::remove_all(dir);
}

// NlNames.nl: a rule named with %name has the enum element 'name_' (C++ keywords included); an unnamed rule whose pattern is
// made only of letters is named after its pattern; any other unnamed rule keeps '_lexeme_N_'.
TEST(NanolexTest, RulesAreNamedByNameCommandOrByLettersOnlyPattern) {
    using Lexer = NlNamesLexer<std::string>;
    std::vector<Token<Lexer::Lexeme>> expectedLexemes = {
        {Lexer::Lexeme::if_, "if"}, {Lexer::Lexeme::loop_, "while"}, {Lexer::Lexeme::_lexeme_3_, "else"},
        {Lexer::Lexeme::word_, "abc"}, {Lexer::Lexeme::_lexeme_6_, "12"}, {Lexer::Lexeme::comment_, "/* x */"},
        {Lexer::Lexeme::string_, "\"s t\""}, {Lexer::Lexeme::for_, "for"} };
    checkLexemes<Lexer, Lexer::Lexeme>("if while else abc 12 /* x */ \"s t\" for", expectedLexemes);
    std::string text("if");
    Lexer lexer(text);
    ASSERT_STREQ("if", lexer.getLexemeName(Lexer::Lexeme::if_));
    ASSERT_STREQ("loop", lexer.getLexemeName(Lexer::Lexeme::loop_));
    ASSERT_STREQ("while", lexer.getLexemeExpression(Lexer::Lexeme::loop_));
    ASSERT_STREQ("comment", lexer.getLexemeName(Lexer::Lexeme::comment_));
}

// NlBackToStart.nl: in the middle of a match, "abc" leads back to the initial state of the main context and "xy" to the
// initial state of Inner.
TEST(NanolexTest, TransitionsBackToInitialState) {
    using Lexer = NlBackToStartLexer<std::string>;
    using L = Lexer::Lexeme;
    std::vector<Token<L>> expectedLexemes = { {L::_lexeme_1_, "abcabcd"}, {L::_lexeme_3_, "abc "}, {L::_lexeme_2_, "<xyzxy>"},
        {L::_lexeme_2_, "abc<>"}, {L::_lexeme_1_, "d"} };
    checkLexemes<Lexer, L>("abcabcdabc <xyzxy>abc<>d", expectedLexemes);
}

// NlAlternation.nl: '|' binds looser than concatenation, "if|else" is "(if)|(else)".
TEST(NanolexTest, AlternationOfSequences) {
    using Lexer = NlAlternationLexer<std::string>;
    using L = Lexer::Lexeme;
    std::vector<Token<L>> expectedLexemes = { {L::keyword_, "if"}, {L::blank_, " "}, {L::keyword_, "else"}, {L::blank_, " "},
        {L::identifier_, "ifse"}, {L::blank_, " "}, {L::identifier_, "iese"}, {L::blank_, " "}, {L::identifier_, "ifelse"} };
    checkLexemes<Lexer, L>("if else ifse iese ifelse", expectedLexemes);
}

// NlNegatedClassInSet.nl: [a\W] is 'a' or any character that is not a word character.
TEST(NanolexTest, NegatedClassInCharacterSet) {
    using Lexer = NlNegatedClassInSetLexer<std::string>;
    using L = Lexer::Lexeme;
    std::vector<Token<L>> expectedLexemes = { {L::other_, "a+ a-"}, {L::word_, "bc"}, {L::other_, "a."},
        {L::word_, "xyz"}, {L::other_, "\xff"} };
    checkLexemes<Lexer, L>("a+ a-bca.xyz\xff", expectedLexemes);
}

// NlRanges.nl: two ranges leave the same state, each to a final state without transition. The second one is tried when
// the character is not in the first one.
TEST(NanolexTest, SecondRangeOfAStateIsTried) {
    using Lexer = NlRangesLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("1b", { {L::digit_, "1"}, {L::letter_, "b"} });
}

// NlRanges.nl: a character in none of the ranges is unknown text, and the lexer advances.
TEST(NanolexTest, CharacterOutOfTheRangesOfAStateIsUnknown) {
    using Lexer = NlRangesLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("?1", { {L::unknown_, "?"}, {L::digit_, "1"} });
}

// NlRepeatedRange.nl: the last character read by [ab]{2} is not in the range.
TEST(NanolexTest, CharacterOutOfTheLastRangeIsUnknown) {
    using Lexer = NlRepeatedRangeLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("ac", { {L::unknown_, "ac"} });
    checkLexemes<Lexer, L>("ab", { {L::pair_, "ab"} });
}

// NlRangeAfterAccept.nl: the longest match is found by the second range of a state that already accepts.
TEST(NanolexTest, SecondRangeIsTriedAfterAShorterAccept) {
    using Lexer = NlRangeAfterAcceptLexer<std::string>;
    using L = Lexer::Lexeme;
    checkLexemes<Lexer, L>("axa1a", { {L::a_letter_, "ax"}, {L::a_digit_, "a1"}, {L::a_, "a"} });
}

// NlInternalNames.nl: description code may use the names that were internal names of the generated lexer before the _nl_
// prefix (a %state member 'c', 'get', 'start', a member named like a context, a context named 'get', labels 'state0' and
// 'fail' in context actions): the lexer compiles and the user data are the ones the actions modify.
TEST(NanolexTest, FormerInternalNamesAreUsableByDescriptionCode) {
    using Lexer = NlInternalNamesLexer<std::string>;
    using L = Lexer::Lexeme;
    std::string text("ab /* x * y */ \"cd\" e /**/ \"\"");
    Lexer lexer(text);
    std::vector<L> lexemes;
    for (auto lexeme = lexer.lex(); lexeme != L::eof_; lexeme = lexer.lex())
        lexemes.push_back(lexeme);
    ASSERT_EQ((std::vector<L>{ L::_lexeme_1_, L::_lexeme_3_, L::_lexeme_4_, L::_lexeme_1_, L::_lexeme_3_, L::_lexeme_4_ }), lexemes);
    ASSERT_EQ(2, lexer.getWords());
    ASSERT_EQ(3, lexer.getParts());     // " x ", "* " and "y " in the first comment
    ASSERT_EQ(2, lexer.getComments());
    ASSERT_EQ(2, lexer.getStrings());
    ASSERT_EQ(3, lexer.getLabels());    // "cd", then the two closing quotes
}

// The description files of the tests build without warnings: they use no internal name of the generated lexer.
TEST(NanolexTest, TestDescriptionsHaveNoWarnings) {
    int count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(NL_DIR))
    {
        if (entry.path().extension() != ".nl")
            continue;
        auto description = readDescription(readText(entry.path()), entry.path().filename().string());
        ASSERT_EQ(std::vector<std::string>{}, description.errors) << entry.path();
        ASSERT_EQ(std::vector<std::string>{}, description.warnings) << entry.path();
        count++;
    }
    ASSERT_LT(0, count);
}

namespace
{
    // a keyword with a push cannot be folded into the table of [a-z]+ (line 4)
    const std::string descriptionWithKeywordInfo = "%keywords_table\n%%\n[0-9]+ %name number\nif %push C\n[a-z]+ %name id\n%context C\n\\) %pop\n";
}

// An information message of the keyword tables is printed at the line of its rule, after generateLexer(); the lexer is
// generated.
TEST(NanolexTest, CliPrintsKeywordTableInfoAtTheLineOfTheRule) {
    auto dir = uniqueTempDir("nanolex_cli_keywords_");
    std::string stderrText;
    int status = runNanolex(dir, "NlCliKeywords", descriptionWithKeywordInfo, stderrText);
    ASSERT_EQ(0, status) << stderrText;
    stderrText.erase(std::remove(stderrText.begin(), stderrText.end(), '\r'), stderrText.end());   // stderr is in text mode
    auto expected = (dir / "NlCliKeywords.nl").string() + "(4): info: rule 'if' stays in the automaton, not in a keyword table: it has a push\n";
    ASSERT_EQ(expected, stderrText);
    ASSERT_TRUE(std::filesystem::exists(dir / "NlCliKeywordsLexer.h"));
    std::filesystem::remove_all(dir);
}

// The warnings of generateLexer() are printed at the line of their rule, for a pushed context too, even when a rule of the
// main context has the same name. With -Werror, nanolex fails once all of them are printed and writes no file.
TEST(NanolexTest, CliPrintsHiddenRuleWarnings) {
    const std::string description = "%%\nif\n\"if\" %name again\n\\( %push C\n%context C\n[a-z]+\nif\n\\) %pop { return; }\n";
    for (bool werror : { false, true })
    {
        auto dir = uniqueTempDir("nanolex_cli_hidden_");
        std::string stderrText;
        int status = runNanolex(dir, "NlCliHidden", description, stderrText, werror ? "-Werror" : "");
        ASSERT_EQ(werror ? 1 : 0, status) << stderrText;
        stderrText.erase(std::remove(stderrText.begin(), stderrText.end(), '\r'), stderrText.end());   // stderr is in text mode
        auto nlFile = (dir / "NlCliHidden.nl").string();
        auto expected = nlFile + "(8): warning: action on a rule of %context 'C' contains 'return'; only main-context actions return a value\n"
                        + nlFile + "(3): warning: rule 'again' is removed from the automaton: it is never accepted, the rule 'if' before it matches all its texts\n"
                        + nlFile + "(7): warning: rule 'if' is removed from the automaton: it is never accepted, the rule '_lexeme_4' before it matches all its texts\n"
                        + (werror ? nlFile + ": warnings treated as errors (-Werror)\n" : "");
        ASSERT_EQ(expected, stderrText);
        ASSERT_EQ(!werror, std::filesystem::exists(dir / "NlCliHiddenLexer.h"));
        std::filesystem::remove_all(dir);
    }
}

// With -Werror, a warning of generateLexer() alone is enough to fail.
TEST(NanolexTest, CliWithWerrorFailsOnHiddenRule) {
    auto dir = uniqueTempDir("nanolex_cli_hidden_werror_");
    std::string stderrText;
    ASSERT_EQ(1, runNanolex(dir, "NlCliHiddenWerror", "%%\n[a-z]+ %name id\nif\n", stderrText, "-Werror"));
    ASSERT_NE(std::string::npos, stderrText.find("(3): warning: rule 'if' is removed")) << stderrText;
    ASSERT_NE(std::string::npos, stderrText.find("warnings treated as errors (-Werror)")) << stderrText;
    ASSERT_FALSE(std::filesystem::exists(dir / "NlCliHiddenWerrorLexer.h"));
    std::filesystem::remove_all(dir);
}

// An information message is not a warning: with -Werror, nanolex still generates the lexer.
TEST(NanolexTest, CliWithWerrorIgnoresKeywordTableInfo) {
    auto dir = uniqueTempDir("nanolex_cli_keywords_werror_");
    std::string stderrText;
    int status = runNanolex(dir, "NlCliKeywordsWerror", descriptionWithKeywordInfo, stderrText, "-Werror");
    ASSERT_EQ(0, status) << stderrText;
    stderrText.erase(std::remove(stderrText.begin(), stderrText.end(), '\r'), stderrText.end());
    auto expected = (dir / "NlCliKeywordsWerror.nl").string() + "(4): info: rule 'if' stays in the automaton, not in a keyword table: it has a push\n";
    ASSERT_EQ(expected, stderrText);
    ASSERT_TRUE(std::filesystem::exists(dir / "NlCliKeywordsWerrorLexer.h"));
    std::filesystem::remove_all(dir);
}
