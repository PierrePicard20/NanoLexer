// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"

// Rules on code points beyond U+00FF, for lexers over every string type (tests/CodePointTestCase.cpp,
// tests/InputDecodingTestCase.cpp). Non-ASCII characters are written as UTF-8 bytes, so that this file does not depend on
// the source encoding of the compiler.
void genUnicodeLexer()
{
    try
    {
        LexerGenerator lexGen("Unicode");

        lexGen.addExpression("\\u{4E2D}", "zhong");             // 中, before the CJK range: wins at the same length
        lexGen.addExpression("[\\u{4E00}-\\u{9FFF}]+", "han");
        lexGen.addExpression("\xC3\xA9", "eacute");             // é in UTF-8: one code point, U+00E9
        lexGen.addExpression("\\x{1F600}", "grinning");         // beyond U+FFFF
        lexGen.addExpression("[a-z]+", "word");
        lexGen.addExpression("[ ]+", "space");
        lexGen.addExpression("[\\u{DC80}-\\u{DCFF}]", "escaped");  // a byte of invalid UTF-8
        lexGen.addExpression("[\\u{D800}-\\u{DFFF}]", "surrogate"); // a lone UTF-16 surrogate
        lexGen.addExpression(".", "other");                     // any code point but '\n'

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
