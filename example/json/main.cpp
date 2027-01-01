// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// Checks a JSON text, prints an outline of its values, and reports the first error with its line and column.
// usage: json [<file.json>]

#include "JsonLexer.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using Lexer = NanoLexer::JsonLexer<std::string>;

// Appends the code point 'c' to 'text', in UTF-8.
void appendUtf8(std::string& text, unsigned c)
{
    if (c < 0x80)
        text += char(c);
    else if (c < 0x800)
    {
        text += char(0xC0 | (c >> 6));
        text += char(0x80 | (c & 0x3F));
    }
    else if (c < 0x10000)
    {
        text += char(0xE0 | (c >> 12));
        text += char(0x80 | ((c >> 6) & 0x3F));
        text += char(0x80 | (c & 0x3F));
    }
    else
    {
        text += char(0xF0 | (c >> 18));
        text += char(0x80 | ((c >> 12) & 0x3F));
        text += char(0x80 | ((c >> 6) & 0x3F));
        text += char(0x80 | (c & 0x3F));
    }
}

// The value of a string lexeme: without its quotes, its escapes decoded. The lexer has checked its syntax.
std::string stringValue(const std::string& lexeme)
{
    auto hex4 = [&](std::size_t i) { return (unsigned)std::stoul(lexeme.substr(i, 4), nullptr, 16); };
    std::string value;
    for (std::size_t i = 1; i + 1 < lexeme.size(); i++)
    {
        if (lexeme[i] != '\\')
        {
            value += lexeme[i];
            continue;
        }
        switch (char c = lexeme[++i])
        {
        case 'b': value += '\b'; break;
        case 'f': value += '\f'; break;
        case 'n': value += '\n'; break;
        case 'r': value += '\r'; break;
        case 't': value += '\t'; break;
        case 'u':
        {
            unsigned code = hex4(i + 1);
            i += 4;
            bool isHigh = code >= 0xD800 && code <= 0xDBFF;
            if (isHigh && lexeme.compare(i + 1, 2, "\\u") == 0 && hex4(i + 3) >= 0xDC00 && hex4(i + 3) <= 0xDFFF)
            {
                code = 0x10000 + ((code - 0xD800) << 10) + (hex4(i + 3) - 0xDC00);
                i += 6;
            }
            bool isLoneSurrogate = code >= 0xD800 && code <= 0xDFFF;
            appendUtf8(value, isLoneSurrogate ? 0xFFFD : code);
            break;
        }
        default: value += c;    // \" \\ \/
        }
    }
    return value;
}

class Parser
{
public:
    explicit Parser(const std::string& text) : lexer{ text } { next(); }

    void run()
    {
        value("", 0);
        if (token.kind != JsonKind::end)
            fail("the end of the text");
    }

private:
    Lexer lexer;
    JsonToken token{ JsonKind::end, "" };

    void next() { token = lexer.lex(); }

    [[noreturn]] void fail(const std::string& expected)
    {
        // the locations are those of the current lexeme, until the next call to lex()
        Lexer::Location at = lexer.getBeginLocation();
        std::string found = token.kind == JsonKind::end ? "the end of the text" : "'" + std::string(lexer.getMatchString()) + "'";
        throw std::runtime_error(std::to_string(at.line) + ":" + std::to_string(at.column) + ": expected " + expected + ", found " + found);
    }

    void expect(JsonKind kind, const std::string& what)
    {
        if (token.kind != kind)
            fail(what);
        next();
    }

    // Reads a value and prints it after 'label'.
    void value(const std::string& label, int depth)
    {
        std::cout << std::string(2 * depth, ' ') << label;
        switch (token.kind)
        {
        case JsonKind::openBrace:
            std::cout << "object\n";
            next();
            if (token.kind != JsonKind::closeBrace)
                while (true)
                {
                    if (token.kind != JsonKind::string)
                        fail("a string");
                    std::string key = stringValue(token.text);
                    next();
                    expect(JsonKind::colon, "':'");
                    value(key + ": ", depth + 1);
                    if (token.kind != JsonKind::comma)
                        break;
                    next();
                }
            expect(JsonKind::closeBrace, "',' or '}'");
            break;
        case JsonKind::openBracket:
            std::cout << "array\n";
            next();
            if (token.kind != JsonKind::closeBracket)
                while (true)
                {
                    value("- ", depth + 1);
                    if (token.kind != JsonKind::comma)
                        break;
                    next();
                }
            expect(JsonKind::closeBracket, "',' or ']'");
            break;
        case JsonKind::string:
            std::cout << "string <" << stringValue(token.text) << ">\n";
            next();
            break;
        case JsonKind::number:
        case JsonKind::true_:
        case JsonKind::false_:
        case JsonKind::null:
            std::cout << token.text << "\n";
            next();
            break;
        default:
            std::cout << "\n";
            fail("a value");
        }
    }
};

int main(int argc, char* argv[])
{
    std::string text = R"({
  "name": "caf\u00E9 \"Le Chat\" \uD83D\uDE00",
  "open": true,
  "tables": [2, 4, 1.5e1],
  "owner": { "phone": null }
})";
    if (argc > 1)
    {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file)
        {
            std::cerr << argv[1] << ": cannot open file\n";
            return 1;
        }
        text.assign(std::istreambuf_iterator<char>(file), {});
    }
    try
    {
        Parser(text).run();
    }
    catch (const std::exception& e)
    {
        std::cout.flush();
        std::cerr << (argc > 1 ? argv[1] : "sample") << ":" << e.what() << "\n";
        return 1;
    }
    return 0;
}
