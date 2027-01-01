// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "lexgen.h"
#include "keywordLexerDefinitions.h"

// Each lexer is generated twice from one definition (keywordLexerDefinitions.h): <Name>Lexer without keyword tables,
// <Name>TableLexer with them. The tests check that both give the same lexemes.
namespace
{
    void generate(const std::string& name, bool table, void (*define)(LexerGenerator&))
    {
        LexerGenerator lexGen(table ? name + "Table" : name, true);
        lexGen.setKeywordsTable(table);
        define(lexGen);
        lexGen.generateLexer();
        lexGen.generateFiles("cpp", outputPath);
    }
}

void genKeywordLexers()
{
    try
    {
        for (bool table : { false, true })
        {
            generate("KwMix", table, KeywordLexers::defineKwMix);
            generate("KwActions", table, KeywordLexers::defineKwActions);
            generate("KwAnyCase", table, KeywordLexers::defineKwAnyCase);
            generate("KwOnlyAnyCase", table, KeywordLexers::defineKwOnlyAnyCase);
            generate("KwOverlap", table, KeywordLexers::defineKwOverlap);
            generate("KwHidden", table, KeywordLexers::defineKwHidden);
            generate("KwUnicode", table, KeywordLexers::defineKwUnicode);
        }
    }
    catch (const NanoLexerException& e)
    {
        for (const auto& msg : e.getMessages())
            std::cout << msg << std::endl;
        exit(1);
    }
}
