// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef KEYWORD_LEXER_DEFINITIONS_H
#define KEYWORD_LEXER_DEFINITIONS_H
#include "../include/NanoLexer.h"
#include <string>
#include <vector>

// The rules of the keyword lexers, shared by testgen (which generates each one with and without keyword tables) and
// by the tests (which check, on the same rules, which keywords are folded).
namespace KeywordLexers
{
    // Keywords with two host rules, next to rules that do not change the folding: an operator, a trailing context
    // with a longer match (if/x), a rule r$ (which wins at the end of a line by a longer match) and a rule that makes
    // the lexer read past an identifier then roll back (an identifier followed by "...").
    inline void defineKwMix(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addExpression("if");
        lexGen.addExpression("while");
        lexGen.addExpression("char16_t", "char16");
        lexGen.addExpression("END");
        lexGen.addVerbatimExpression("+=", "plusAssign");
        lexGen.addVerbatimExpression("+", "plus");
        lexGen.addExpression("if/x", "ifx");
        lexGen.addExpression("[a-z][a-z_0-9]*$", "idAtLineEnd");
        lexGen.addExpression("[a-z][a-z_0-9]*", "id");          // host of if, while, char16_t
        lexGen.addExpression("[A-Z]+", "upper");                // host of END
        lexGen.addExpression("[a-z]+\\.\\.\\.", "ellipsis");
        lexGen.addExpression("[ \\t\\r\\n]+", "blank");
    }

    // Actions of keywords (less(), get(), unget(), accept()), of a keyword without action (the default action) and of
    // the host rule, each logging its name.
    inline void defineKwActions(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addPrologue("#include <string>");
        lexGen.addStateMembers("            std::string log;");
        lexGen.addPublicMembers("        inline const std::string& getLog() const { return current.log; }");
        lexGen.declareLexeme("bang");
        lexGen.addDefaultMainContextOnMatch("log += \"default;\"; return getAcceptedLexeme();");
        lexGen.addExpression("do")
            ->addOnMatchCode("log += \"do;\"; return getAcceptedLexeme();");
        lexGen.addExpression("done")
            ->addOnMatchCode("log += \"done;\"; less(2); return getAcceptedLexeme();");
        lexGen.addExpression("peek")
            ->addOnMatchCode("int c = get(); if (c == '!') accept(Lexeme::bang_); else if (c != eof) unget(); log += \"peek;\"; return getAcceptedLexeme();");
        lexGen.addExpression("skip");
        lexGen.addExpression("[a-z]+", "id")
            ->addOnMatchCode("log += \"id;\"; return getAcceptedLexeme();");
        lexGen.addExpression("[ !]+", "blank")
            ->addOnMatchCode("");
    }

    // Case-insensitive keywords, next to an exact one that one of them covers (If before (?i:if)), with their own action,
    // the default one or a longer match to roll back from. The identifiers are Unicode, to try the look-alikes of ASCII
    // letters.
    inline void defineKwAnyCase(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addPrologue("#include <string>");
        lexGen.addStateMembers("            std::string log;");
        lexGen.addPublicMembers("        inline const std::string& getLog() const { return current.log; }");
        lexGen.addDefaultMainContextOnMatch("log += \"default;\"; return getAcceptedLexeme();");
        lexGen.addExpression("If", "exactIf");
        lexGen.addExpression("(?i:if)", "anyIf");
        lexGen.addExpression("(?i:SELECT)", "select")
            ->addOnMatchCode("log += \"select;\"; return getAcceptedLexeme();");
        lexGen.addExpression("(?i:like)", "like");
        lexGen.addExpression("(?i:end)_(?i:utf8)", "endUtf8");
        lexGen.addExpression("[0-9]+", "number");
        lexGen.addExpression("[\\p{XID_Start}_]\\p{XID_Continue}*", "id")
            ->addOnMatchCode("log += \"id;\"; return getAcceptedLexeme();");
        lexGen.addExpression("[a-zA-Z]+\\.\\.\\.", "ellipsis");
        lexGen.addExpression("[ \\t\\r\\n]+", "blank");
    }

    // Case-insensitive keywords only: no table of exact keywords.
    inline void defineKwOnlyAnyCase(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addExpression("(?i:begin)", "begin");
        lexGen.addExpression("(?i:x1)", "x1");
        lexGen.addExpression("[a-zA-Z0-9]+", "id");
        lexGen.addExpression(" +", "blank");
    }

    // Case-insensitive keywords next to rules that match some or all of their variants: rules never accepted (hiddenIf,
    // hiddenDo), and a rule before the keyword (upper wins on SELECT) which is a host rule too (of ABC).
    inline void defineKwOverlap(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addExpression("(?i:if)", "anyIf");
        lexGen.addExpression("if", "hiddenIf");
        lexGen.addExpression("(?i:do)", "anyDo");
        lexGen.addExpression("(?i:DO)", "hiddenDo");
        lexGen.addExpression("ABC", "abc");
        lexGen.addExpression("[A-Z]+", "upper");
        lexGen.addExpression("(?i:select)", "select");
        lexGen.addExpression("[a-zA-Z]+", "id");
        lexGen.addExpression(" +", "blank");
    }

    // Hidden rules, removed from the automaton with a warning: exactIf (reported by the action of question all the same),
    // doAgain and while in the main context, 'if' in the pushed one.
    inline void defineKwHidden(NanoLexer::LexerGenerator& lexGen)
    {
        lexGen.addExpression("(?i:if)", "anyIf");
        lexGen.addExpression("if", "exactIf");
        lexGen.addExpression("do");
        lexGen.addVerbatimExpression("do", "doAgain");
        lexGen.addVerbatimExpression("?", "question")
            ->addOnMatchCode("accept(Lexeme::exactIf_); return getAcceptedLexeme();");
        lexGen.addExpression("[a-zA-Z]+", "id");
        lexGen.addExpression("while");
        lexGen.addVerbatimExpression("(", "open")->setPushContext("Group");
        lexGen.addExpression(" +", "blank");
        lexGen.newContext("Group");
        lexGen.addExpression("[a-z ]+", "text");
        lexGen.addExpression("if");
        lexGen.addVerbatimExpression(")", "close")->setPopAction();
    }

    inline const std::vector<std::string> unicodeKeywords = {
        "break", "case", "catch", "class", "const", "continue", "default", "delete", "do", "else",
        "enum", "export", "extends", "false", "finally", "for", "function", "if", "import", "in",
        "new", "null", "return", "super", "switch", "this", "throw", "true", "try", "while" };

    // Keywords before an identifier rule on Unicode properties.
    inline void defineKwUnicode(NanoLexer::LexerGenerator& lexGen)
    {
        for (const auto& keyword : unicodeKeywords)
            lexGen.addExpression(keyword);
        lexGen.addExpression("\\p{XID_Start}\\p{XID_Continue}*", "id");
        lexGen.addExpression("\\p{White_Space}+", "blank");
    }
}

#endif
