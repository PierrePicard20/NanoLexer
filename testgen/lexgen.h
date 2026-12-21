#ifndef LEXGEN_H
#define LEXGEN_H
#include <iostream>
#include "../include/NanoLexer.h"

using namespace NanoLexer;

extern std::string outputPath;

void genSimpleLexer1();
void genArithmeticExpressionLexer();
void genCppLexer();
void genCMultilineCommentLexer();
void genStateLexers();
void genUnicodeLexer();
void genKeywordLexers();
void genVerbatimLexer();

#endif
