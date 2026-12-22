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
