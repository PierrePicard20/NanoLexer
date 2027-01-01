// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "UnicodeProperties.h"
#include "UnicodeData.h"

#include <algorithm>
#include <string_view>

namespace RegularExpression
{
	namespace
	{
		using Aliases = std::span<const UnicodeData::Alias>;
		using NamedSets = std::span<const UnicodeData::NamedSet>;

		// Loose matching (UAX #44, LM3), as normalize() of tools/generateUnicodeData.py.
		std::string normalize(std::string_view name)
		{
			std::string normalized;
			for (char c : name)
			{
				if (c == ' ' || (c >= '\t' && c <= '\r') || c == '-' || c == '_')
					continue;
				normalized += (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
			}
			return normalized;
		}

		std::string trim(const std::string& text)
		{
			const char* const blanks = " \t\n\v\f\r";
			auto first = text.find_first_not_of(blanks);
			return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(blanks) - first + 1);
		}

		// The identifier of a normalized name; empty if the name is unknown.
		std::string_view findId(Aliases aliases, const std::string& name)
		{
			auto alias = std::find_if(aliases.begin(), aliases.end(), [&](const auto& a) { return a.name == name; });
			return alias == aliases.end() ? std::string_view() : std::string_view(alias->id);
		}

		// The union of the sets whose identifier is selected.
		template <typename Selected>
		const Set* unionOf(NamedSets sets, Selected selected, Arena& arena)
		{
			auto result = arena.make<MultiInterval>(arena);
			for (const auto& set : sets)
			{
				if (selected(std::string_view(set.id)))
					for (const auto& range : set.ranges)
						result->addInterval(Interval(range.first, range.last));
			}
			return result;
		}

		const Set* setOf(NamedSets sets, std::string_view id, Arena& arena)
		{
			return unionOf(sets, [&](std::string_view s) { return s == id; }, arena);
		}

		const Set* generalCategory(std::string_view id, Arena& arena)
		{
			if (id == "LC")
				return unionOf(UnicodeData::generalCategories, [](std::string_view s) { return s == "Lu" || s == "Ll" || s == "Lt"; }, arena);
			if (id.size() == 1)		// a grouping: every value starting with its letter
				return unionOf(UnicodeData::generalCategories, [&](std::string_view s) { return s[0] == id[0]; }, arena);
			return setOf(UnicodeData::generalCategories, id, arena);
		}

		// \p{name}
		UnicodePropertyResult findBareName(const std::string& text, Arena& arena)
		{
			const auto name = normalize(text);
			if (auto id = findId(UnicodeData::generalCategoryAliases, name); !id.empty())
				return { generalCategory(id, arena), "" };
			if (auto id = findId(UnicodeData::binaryPropertyAliases, name); !id.empty())
				return { setOf(UnicodeData::binaryProperties, id, arena), "" };
			if (name == "any")
				return { WholeSet::get(), "" };
			if (name == "ascii")
				return { arena.make<Interval>(0, 0x7F), "" };
			if (name == "assigned")
				return { generalCategory("Cn", arena)->reverse(arena), "" };
			if (!findId(UnicodeData::propertyAliases, name).empty())
				return { nullptr, "Unicode property '" + text + "' expects a value (\\p{" + text + "=...})" };
			if (!findId(UnicodeData::scriptAliases, name).empty())
				return { nullptr, "Script '" + text + "' without its property (write \\p{sc=" + text + "} for Script or \\p{scx=" + text + "} for Script_Extensions)" };
			return { nullptr, "Unknown or unsupported Unicode property '" + text + "'" };
		}

		// \p{property=value}
		UnicodePropertyResult findValue(const std::string& property, const std::string& value, Arena& arena)
		{
			const auto propertyName = normalize(property), valueName = normalize(value);
			const auto propertyId = findId(UnicodeData::propertyAliases, propertyName);
			if (propertyId.empty())
			{
				if (findBareName(property, arena).set)	// a binary property, Any... or a General_Category value
					return { nullptr, "Unicode property '" + property + "' takes no value" };
				return { nullptr, "Unknown or unsupported Unicode property '" + property + "'" };
			}
			const bool isCategory = propertyId == "gc";
			const auto valueId = findId(isCategory ? UnicodeData::generalCategoryAliases : UnicodeData::scriptAliases, valueName);
			if (valueId.empty())
				return { nullptr, "Unknown value '" + value + "' of the Unicode property '" + property + "' (Unicode " + UnicodeData::version + ")" };
			if (isCategory)
				return { generalCategory(valueId, arena), "" };
			return { setOf(propertyId == "sc" ? UnicodeData::scripts : UnicodeData::scriptExtensions, valueId, arena), "" };
		}
	}

	UnicodePropertyResult findUnicodeProperty(const std::string& text, Arena& arena)
	{
		const auto equal = text.find('=');
		if (equal == std::string::npos)
			return findBareName(trim(text), arena);
		return findValue(trim(text.substr(0, equal)), trim(text.substr(equal + 1)), arena);
	}
}
