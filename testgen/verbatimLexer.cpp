// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"

// Verbatim expressions, each matching exactly its text, whatever it contains (tests/QuotedStringTestCase.cpp). The macro
// L exists, so that "{L}" would expand it if the text were not taken literally.
void genVerbatimLexer()
{
    try
    {
        LexerGenerator lexGen("Verbatim");

        lexGen.addMacro("[0-9]", "L");
        lexGen.addVerbatimExpression("\\d", "backslash_d");
        lexGen.addVerbatimExpression("{L}", "macro_text");
        lexGen.addVerbatimExpression("a\"b", "quote_text");
        lexGen.addVerbatimExpression("\\", "backslash");
        lexGen.addVerbatimExpression("\"", "quote");
        lexGen.addVerbatimExpression("[:digit:]", "posix_text");
        lexGen.addVerbatimExpression("$", "dollar");
        lexGen.addVerbatimExpression("^", "caret");
        lexGen.addVerbatimExpression("a|b", "alternation_text");
        lexGen.addVerbatimExpression("\xC3\xA9", "eacute");    // é in UTF-8
        lexGen.addExpression("[ ]+", "space");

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
