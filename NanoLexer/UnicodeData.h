// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <span>

// The tables of the Unicode Character Database used by UnicodeProperties.cpp and CaseFolding.cpp, defined by
// UnicodeData.cpp, which tools/generateUnicodeData.py generates.
namespace UnicodeData
{
	struct Range
	{
		char32_t first, last;
	};

	// The code points having a property, or a value of a property: sorted, disjoint and not adjacent ranges.
	struct NamedSet
	{
		const char* id;		// a short value name (Lu, Grek), or the long name of a binary property
		std::span<const Range> ranges;
	};

	// A name of a property or of a value, normalized for loose matching: in lower case, without space, '-' nor '_'.
	struct Alias
	{
		const char* name;
		const char* id;
	};

	// Two different code points with the same simple case folding, both ASCII or both not.
	struct CaseEquivalent
	{
		char32_t character;
		char32_t equivalent;
	};

	extern const char* const version;	// of Unicode

	extern const std::span<const Alias> propertyAliases;		// of the properties taking a value: gc, sc, scx
	extern const std::span<const Alias> binaryPropertyAliases;
	extern const std::span<const Alias> generalCategoryAliases;	// groupings included (L, LC, M...), which have no NamedSet
	extern const std::span<const Alias> scriptAliases;			// of the values of Script and Script_Extensions

	extern const std::span<const NamedSet> binaryProperties;
	extern const std::span<const NamedSet> generalCategories;
	extern const std::span<const NamedSet> scripts;
	extern const std::span<const NamedSet> scriptExtensions;

	extern const std::span<const CaseEquivalent> caseEquivalents;	// sorted by character: one entry per ordered pair
}
