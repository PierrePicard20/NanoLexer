// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <vector>
#include <functional>
#include "LexerTreeNode.h"

// Looks up a macro of the generator whose expression is parsed. Returns false if the macro is unknown; otherwise sets
// 'tree' to the macro's tree, the one it has in a group (?i:...) if 'caseInsensitive'.
using MacroLookup = std::function<bool(const std::string& name, bool caseInsensitive, RegularExpression::BaseLexerTreeNode*& tree)>;

// All the state of one parse, passed to the pure Bison parser. Only the Flex scanner keeps global state (its position,
// start condition, between quotes or brackets, and buffer), reset at the start of each parse.
struct ParseContext
{
	ParseContext(RegularExpression::Arena& arena_, const MacroLookup& macros_, const std::string& postfixMsg_, bool isRule_)
		:arena(arena_), macros(macros_), postfixMsg(postfixMsg_), isRule(isRule_)
	{
	}

	RegularExpression::Arena&	arena;			// of the generator: receives the parsed tree
	const MacroLookup&			macros;			// used only during the parse: the parser keeps no macro afterwards
	std::string					postfixMsg;		// appended to each error message
	const bool					isRule;			// false for a macro, where the anchor '^', the trailing context operator '/' and a final '$' are errors
	// number of groups (?i:...) open around what the parser builds; starts at 1 when the whole expression is parsed as in such
	// a group. Counted by the parser, not by the scanner, which may be one token ahead
	int							caseInsensitiveDepth = 0;
	std::size_t					length = 0;		// of the expression parsed
	std::size_t					readLength = 0;	// read by the scanner so far, up to the end of the current token
	std::vector<std::string>	errorMessages;	// of this parse
	std::string					macroName;		// of the last _MACRO_ token, set by the scanner
	// the last node built. Once the parse is over, it is the parsed tree; after a syntax error, the last node built
	// before the error, or one that matches nothing: never null
	RegularExpression::BaseLexerTreeNode*	lastNode = nullptr;
	// of a rule r/s: the tree of 's', 'lastNode' being the one of 'r'; of a rule r$: a LineEndNode. Null for any other rule
	// and after a syntax error
	RegularExpression::BaseLexerTreeNode*	trailingNode = nullptr;
	bool						atLineStart = false;	// true for a rule ^r
};

// Parses 'str' with 'context'; errors are in context.errorMessages. Returns the parsed tree (see ParseContext::lastNode);
// the trailing context of a rule, if any, is in context.trailingNode, and its anchor '^' in context.atLineStart.
RegularExpression::BaseLexerTreeNode* parseString(const char* str, ParseContext& context);
