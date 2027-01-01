// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"

void genCMultilineCommentLexer()
{
    try
    {
        LexerGenerator lexGen("Comments");

        auto actionOnNewLine = "line++; row = 1; return getAcceptedLexeme();";
        auto actionOnAllOtherLexeme = "row += getMatchLength()-nbCharToSubstract; return getAcceptedLexeme();";

        lexGen.addOnStartLex("                nbCharToSubstract = 0;");
        lexGen.addStateMembers("            int line,row,nbCharToSubstract;");     // add fields to the lexer state, seen by the actions
        lexGen.addOnCreate("                line = 1; row = 1;");                   // initialize the fields in the lexer constructor
        lexGen.addPublicMembers(R"*(        inline int getCurrentLine() const {return current.line;}
            inline int getCurrentRow() const {return current.row;})*");
        lexGen.addDefaultMainContextOnMatch(actionOnAllOtherLexeme);

        // by default, without having declared a new context, any new expression is added to the main context
        lexGen.addExpression("\\n|(\\r\\n)", "new_line")
            ->addOnMatchCode(actionOnNewLine);
        lexGen.addExpression("\\/\\*", "multilineComment")        // when the begining of a multiline C comment is matched, the context 'Comment' is pushed.
            ->setPushContext("Comment");

        // after the declaration of a new context (with the method newContext() below), any new expression is added to that context
        // 
        lexGen.newContext("Comment");               // context 'Comment' purpose is to specifically match the rest of a multiline C comment
        lexGen.addExpression("\\n|(\\r\\n)")
            ->addOnMatchCode("line++; row = 1; nbCharToSubstract = getMatchLength();");
        lexGen.addExpression("[^\\*\\r\\n]+");       // match any character but '*' or new line
        lexGen.addExpression("\\*+[^\\*\\/\\r\\n]"); // match at least 1 '*' followed by any character but '*', '/' or new line
        lexGen.addExpression("\\*+\\/")              // match the closing pattern of the comment ('*/') => pop the context and return to the main one
            ->setPopAction();

        lexGen.generateLexer();
        lexGen.generateFiles("cpp", outputPath);
    }
    catch (const NanoLexerException& e)
    {
        for (const auto& msg : e.getMessages())
            std::cout << msg << std::endl;
        exit(1);
    }
}
