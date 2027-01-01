// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "../include/NanoLexer.h"

#include <string>

// The first error message of the rule 'expression', named "e" and parsed as soon as it is added; "" without error.
inline std::string expressionError(const std::string& expression)
{
    NanoLexer::LexerGenerator lexGen("test", true);
    try
    {
        lexGen.addExpression(expression, "e");
    }
    catch (const NanoLexer::NanoLexerException& e)
    {
        return e.getMessages().front();
    }
    return "";
}
