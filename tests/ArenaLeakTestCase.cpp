// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include "../include/NanoLexer.h"
#include "../NanoLexer/LexerTreeNode.h"

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

using namespace NanoLexer;

namespace
{
    // A generator with a macro, a pushed context with a pop rule, and expressions covering every node type
    // (concatenation, alternation, ?, +, *, {n}, {n,m}, {n,}, range, negated range, '.', predefined classes, macro,
    // verbatim string) and every set type (intervals, multi-intervals, negated classes, and the empty and whole sets
    // produced while the DFA is built).
    void buildAndGenerate()
    {
        LexerGenerator generator("ArenaLeak");
        generator.addMacro("[0-9]", "D");
        generator.addExpression("{D}+(\\.{D}*)?", "number");
        generator.addExpression("if|else", "keyword");
        generator.addExpression("a{2}b{2,3}c{2,}", "repeat");
        generator.addExpression("[^a-z\\n]", "notLower");
        generator.addExpression("\\w+", "word");
        generator.addExpression("[:space:]|\\S\\D", "classes");
        generator.addVerbatimExpression("+=", "plusAssign");
        generator.addExpression(".", "any");
        generator.addExpression("\"/*\"", "commentStart")->setPushContext("comment");
        generator.addExpression("\\p{sc=Greek}[\\P{L}\\p{Any}]|\\p{ASCII}\\P{Assigned}", "properties");
        generator.addExpression("{D}+/(\\.|;)", "wordBeforeSign");
        generator.addExpression("(?i:{D}k[a-c]\\u{E9})", "caseInsensitive");
        generator.newContext("comment");
        generator.addExpression("\"*/\"", "commentEnd")->setPopAction();
        generator.addExpression("\\W|[^\\*]", "commentChar");
        generator.addExpression(".", "commentAny");
        generator.generateLexer();
    }
}

// Destroying a generator releases every node and set it created: they all live in its arena
// (docs/adr/0001-syntax-tree-in-monotonic-arena.md).
TEST(ArenaTest, GeneratorLeavesNoHeapBlock) {
#if defined(_MSC_VER) && defined(_DEBUG)
    // the static objects created on first use are created before the first checkpoint: the predefined sets, and the
    // ones of the runtime library (locale facets of the streams used by generateLexer())
    RegularExpression::Set::getWordSet();
    RegularExpression::Set::getAlphabeticSet();
    RegularExpression::Set::getAlphanumericSet();
    RegularExpression::Set::getLowerSet();
    RegularExpression::Set::getUpperSet();
    RegularExpression::Set::getDigitSet();
    RegularExpression::Set::getHexaDigitSet();
    RegularExpression::Set::getSpaceSet();
    RegularExpression::Set::getBlankSet();
    RegularExpression::Set::getControlSet();
    RegularExpression::Set::getPrintSet();
    RegularExpression::Set::getGraphSet();
    RegularExpression::Set::getPunctSet();
    RegularExpression::EmptySet::get();
    RegularExpression::WholeSet::get();
    buildAndGenerate();

    _CrtMemState before, after, difference;
    _CrtMemCheckpoint(&before);
    buildAndGenerate();
    _CrtMemCheckpoint(&after);

    if (_CrtMemDifference(&difference, &before, &after))
    {
        _CrtMemDumpStatistics(&difference);
        FAIL() << "heap blocks left after the generator was destroyed: " << difference.lCounts[_NORMAL_BLOCK]
            << " normal, " << difference.lCounts[_CLIENT_BLOCK] << " client";
    }
#else
    GTEST_SKIP() << "needs the MSVC debug heap";
#endif
}
