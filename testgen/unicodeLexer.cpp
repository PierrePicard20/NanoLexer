#include "lexgen.h"

// Rules on code points beyond U+00FF, for a lexer over std::u32string (tests/CodePointTestCase.cpp). Non-ASCII characters
// are written as UTF-8 bytes, so that this file does not depend on the source encoding of the compiler.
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
