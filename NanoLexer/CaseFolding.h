// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "LexerTreeNode.h"

namespace RegularExpression
{
	// Adds to 'set' every character equivalent, without regard to case, to a character of 'interval': those with the same
	// simple case folding, except that an ASCII and a non-ASCII character are never equivalent
	// (docs/adr/0007-case-insensitivity-separates-ascii.md).
	void addCaseEquivalents(MultiInterval& set, const Interval& interval);
}
