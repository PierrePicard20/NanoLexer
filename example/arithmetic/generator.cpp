// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// Generates ArithmeticLexer.h with the C++ API of NanoLexer.
// usage: generate_arithmetic <output directory>

#include <NanoLexer.h>
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        std::cerr << "usage: generate_arithmetic <output directory>\n";
        return 2;
    }
    try
    {
        // The generated class is ArithmeticLexer, in ArithmeticLexer.h.
        NanoLexer::LexerGenerator gen("Arithmetic");

        // Macros: named expressions, used by the rules as {name}.
        gen.addMacro("[0-9]+", "Digits");
        gen.addMacro("[eE][\\+\\-]?{Digits}", "Exponent");

        // Rules: each one is a lexeme, Lexeme::number_, Lexeme::identifier_...
        gen.addExpression("{Digits}(\\.{Digits})?{Exponent}?", "number");
        gen.addExpression("[a-zA-Z_][a-zA-Z0-9_]*", "identifier");

        // No character is special in a verbatim expression: no escape is needed.
        gen.addVerbatimExpression("+", "plus");
        gen.addVerbatimExpression("-", "minus");
        gen.addVerbatimExpression("*", "multiply");
        gen.addVerbatimExpression("/", "divide");
        gen.addVerbatimExpression("^", "power");
        gen.addVerbatimExpression("(", "open_paren");
        gen.addVerbatimExpression(")", "close_paren");

        // An action that returns nothing: lex() ignores the blanks and goes on with the next lexeme.
        gen.addExpression("[ \\t\\r\\n]+", "blank")->addOnMatchCode("");

        gen.generateLexer();
        for (const auto& warning : gen.getWarnings())
            std::cerr << "warning: " << warning.ruleName << ": " << warning.message << "\n";

        // "cpp" is the skeleton, in lexer_sk/cpp. A relative output directory would start from the directory of this
        // program, not from the current one.
        gen.generateFiles("cpp", argv[1]);
    }
    catch (const NanoLexer::NanoLexerException& e)
    {
        for (const auto& message : e.getMessages())
            std::cerr << "error: " << message << "\n";
        return 1;
    }
    return 0;
}
