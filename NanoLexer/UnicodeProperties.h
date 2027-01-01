// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include "LexerTreeNode.h"

namespace RegularExpression
{
	// The result of findUnicodeProperty(): a set, or a null set and an error message.
	struct UnicodePropertyResult
	{
		const Set*	set = nullptr;
		std::string	error;
	};

	// The code points of the Unicode property class \p{text}, created in 'arena'. 'text' is a binary property
	// ("Alphabetic"), a General_Category value ("Lu") or "Property=Value" ("sc=Greek"), by any of their aliases, with
	// loose matching: case, spaces, '-' and '_' are ignored.
	UnicodePropertyResult findUnicodeProperty(const std::string& text, Arena& arena);
}
