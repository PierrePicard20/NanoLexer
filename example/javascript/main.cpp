// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// Lists the lexemes of a JavaScript source with their locations.
// usage: javascript [<file.js>]

#include "JavaScriptLexer.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

using Lexer = NanoLexer::JavaScriptLexer<std::string>;
using Lexeme = Lexer::Lexeme;

int main(int argc, char* argv[])
{
    std::string source =
        "const ratio = total / count / 2;   // divisions\r\n"
        "const words = text.split(/[/\\s]+/gu);\r\n"
        "let message = `${words.map(w => `<${w}>`)} found`;\r\n";
    if (argc > 1)
    {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file)
        {
            std::cerr << argv[1] << ": cannot open file\n";
            return 1;
        }
        source.assign(std::istreambuf_iterator<char>(file), {});
    }

    // The line ends of JavaScript: \r\n, \r, U+2028 and U+2029 are read as \n.
    Lexer lexer(source, { .lineEnds = Lexer::LineEnds::EcmaScript });
    bool failed = false;
    for (Lexeme l = lexer.lex(); l != Lexeme::eof_; l = lexer.lex())
    {
        Lexer::Location begin = lexer.getBeginLocation();
        std::cout << begin.line << ":" << begin.column << "\t" << lexer.getLexemeName(l) << "\t" << lexer.getMatchString() << "\n";
        failed = failed || l == Lexeme::unknown_;
    }
    return failed ? 1 : 0;
}
