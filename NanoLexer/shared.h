#pragma once

#include <string>
#include <memory>
#include <functional>
#include "LexerTreeNode.h"

// Looks up a macro of the generator whose expression is parsed. Returns false if the macro is unknown; otherwise sets
// 'tree' to the macro's tree, null if the macro has a syntax error (already reported).
using MacroLookup = std::function<bool(const std::string& name, std::shared_ptr<RegularExpression::BaseLexerTreeNode>& tree)>;

// 'macros' is used only during the call: the parser keeps no macro afterwards.
std::shared_ptr<RegularExpression::BaseLexerTreeNode> parseString(const char* str, const std::string& postfixMsg_, const MacroLookup& macros);

// share token _MACRO_ between lexer and parser
extern std::string macroName;

// error management
const std::vector<std::string>& getParsingErrorMessages();
