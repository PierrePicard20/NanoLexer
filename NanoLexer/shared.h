#pragma once

#include <string>
#include <vector>
#include <functional>
#include "LexerTreeNode.h"

// Looks up a macro of the generator whose expression is parsed. Returns false if the macro is unknown; otherwise sets
// 'tree' to the macro's tree, null if the macro has a syntax error (already reported).
using MacroLookup = std::function<bool(const std::string& name, RegularExpression::BaseLexerTreeNode*& tree)>;

// All the state of one parse, passed to the pure Bison parser. Only the Flex scanner keeps global state (its position,
// verbatim mode and buffer), reset at the start of each parse.
struct ParseContext
{
	ParseContext(RegularExpression::Arena& arena_, const MacroLookup& macros_, const std::string& postfixMsg_)
		:arena(arena_), macros(macros_), postfixMsg(postfixMsg_)
	{
	}

	RegularExpression::Arena&	arena;			// of the generator: receives the parsed tree
	const MacroLookup&			macros;			// used only during the parse: the parser keeps no macro afterwards
	std::string					postfixMsg;		// appended to each error message
	std::vector<std::string>	errorMessages;	// of this parse
	std::string					macroName;		// of the last _MACRO_ token, set by the scanner
	// the last node built. Once the parse is over, it is the parsed tree; after a syntax error, the last node built
	// before the error
	RegularExpression::BaseLexerTreeNode*	lastNode = nullptr;
};

// Parses 'str' with 'context'; errors are in context.errorMessages. Returns the parsed tree (see ParseContext::lastNode).
RegularExpression::BaseLexerTreeNode* parseString(const char* str, ParseContext& context);
