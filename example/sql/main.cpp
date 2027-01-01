// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// Rewrites an SQL query: keywords in upper case, one clause per line, without comments; then lists its identifiers.
// usage: sql [<file.sql>], a file in UTF-8

#include "SqlLexer.h"
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <string>

using Lexer = NanoLexer::SqlLexer<std::string>;
using Lexeme = Lexer::Lexeme;

// The elements of Lexeme are in the order of the rules: the keywords are the first ones in Sql.nl.
bool isKeyword(Lexeme l)
{
    return l >= Lexeme::select_ && l <= Lexeme::desc_;
}

bool startsClause(Lexeme l)
{
    switch (l)
    {
    case Lexeme::from_: case Lexeme::where_: case Lexeme::left_: case Lexeme::group_: case Lexeme::order_: case Lexeme::limit_:
        return true;
    default:
        return false;
    }
}

int main(int argc, char* argv[])
{
    std::string query =
        "select c.name, Count(*) as total -- the best customers\n"
        "from customers c left join orders o on o.customer = c.id\n"
        "where c.\"zip code\" Like '75%' /* Paris /* not its suburbs */ */ and o.total >= 12.50\n"
        "group by c.name order by total desc limit 10;\n";
    if (argc > 1)
    {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file)
        {
            std::cerr << argv[1] << ": cannot open file\n";
            return 1;
        }
        query.assign(std::istreambuf_iterator<char>(file), {});
    }

    Lexer lexer(query);
    std::set<std::string> identifiers;
    Lexeme previous = Lexeme::eof_;
    std::string previousText;
    for (Lexeme l = lexer.lex(); l != Lexeme::eof_; l = lexer.lex())
    {
        std::string text(lexer.getMatchString());
        if (l == Lexeme::unknown_)
        {
            std::cout.flush();
            std::cerr << "\nerror: unexpected text '" << text << "'\n";
            return 1;
        }
        if (isKeyword(l))
            for (char& c : text)
                c = (char)std::toupper((unsigned char)c);
        else if (l == Lexeme::identifier_ || l == Lexeme::quoted_identifier_)
            identifiers.insert(text);

        bool glued = previousText == "(" || previousText == "." || text == ")" || text == "," || text == "." || text == ";"
            || (text == "(" && previous == Lexeme::identifier_);
        if (startsClause(l))
            std::cout << "\n";
        else if (previous != Lexeme::eof_ && !glued)
            std::cout << " ";
        std::cout << text;
        previous = l;
        previousText = text;
    }
    std::cout << "\n\nidentifiers:";
    for (const auto& identifier : identifiers)
        std::cout << " " << identifier;
    std::cout << "\n";
    return 0;
}
