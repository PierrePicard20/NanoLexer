// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// A calculator: a recursive descent parser on top of the generated lexer.
// usage: arithmetic ["<expression>"]

#include "ArithmeticLexer.h"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <string>

using Lexer = NanoLexer::ArithmeticLexer<std::string>;
using Lexeme = Lexer::Lexeme;

// expression: term (('+' | '-') term)*
// term:       factor (('*' | '/') factor)*
// factor:     '-' factor | primary ('^' factor)?
// primary:    number | 'pi' | 'e' | '(' expression ')'
class Calculator
{
public:
    explicit Calculator(const std::string& text) : lexer{ text } { next(); }

    double run()
    {
        double value = expression();
        if (current != Lexeme::eof_)
            fail("an operator");
        return value;
    }

private:
    Lexer lexer;
    Lexeme current = Lexeme::eof_;

    void next() { current = lexer.lex(); }

    // Moves to the next lexeme if the current one is 'expected'.
    bool accept(Lexeme expected)
    {
        if (current != expected)
            return false;
        next();
        return true;
    }

    [[noreturn]] void fail(const std::string& expected)
    {
        std::string found = current == Lexeme::eof_ ? "the end" : "'" + std::string(lexer.getMatchString()) + "'";
        throw std::runtime_error("expected " + expected + ", found " + found + " (" + lexer.getLexemeName(current) + ")");
    }

    double expression()
    {
        double value = term();
        while (true)
        {
            if (accept(Lexeme::plus_))
                value += term();
            else if (accept(Lexeme::minus_))
                value -= term();
            else
                return value;
        }
    }

    double term()
    {
        double value = factor();
        while (true)
        {
            if (accept(Lexeme::multiply_))
                value *= factor();
            else if (accept(Lexeme::divide_))
                value /= factor();
            else
                return value;
        }
    }

    double factor()
    {
        if (accept(Lexeme::minus_))
            return -factor();
        double value = primary();
        return accept(Lexeme::power_) ? std::pow(value, factor()) : value;
    }

    double primary()
    {
        // The match string is a view on the input: copy it before moving to the next lexeme.
        std::string text(lexer.getMatchString());
        if (accept(Lexeme::number_))
            return std::stod(text);
        if (current == Lexeme::identifier_ && (text == "pi" || text == "e"))
        {
            next();
            return text == "pi" ? std::numbers::pi : std::numbers::e;
        }
        if (accept(Lexeme::open_paren_))
        {
            double value = expression();
            if (!accept(Lexeme::close_paren_))
                fail("')'");
            return value;
        }
        fail("a number, 'pi', 'e' or '('");
    }
};

int main(int argc, char* argv[])
{
    // The lexer reads the string in place: it must outlive the lexer.
    std::string text = argc > 1 ? argv[1] : "3.5 + 2 * (10 - 2^3) / 4e0";
    try
    {
        std::cout << text << " = " << Calculator(text).run() << "\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << text << "\nerror: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
