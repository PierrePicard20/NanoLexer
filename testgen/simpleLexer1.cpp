// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"

void genSimpleLexer1()
{
    try
    {
        LexerGenerator lexGen("Simple1");

        lexGen.addExpression("class", "class");         // a keyword
        lexGen.addExpression("while");                  // unnamed keyword: named after itself, 'while_'
        lexGen.addExpression("\"if\"");                 // unnamed quoted keyword: not only letters, '_lexeme_3_'
        lexGen.addExpression("[a-zA-Z0-9]+", "id");
        lexGen.addExpression("[ \t]+", "whitespace");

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
