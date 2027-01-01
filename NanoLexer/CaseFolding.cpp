// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "CaseFolding.h"
#include "UnicodeData.h"

#include <algorithm>

namespace RegularExpression
{
	void addCaseEquivalents(MultiInterval& set, const Interval& interval)
	{
		const auto pairs = UnicodeData::caseEquivalents;
		auto pair = std::lower_bound(pairs.begin(), pairs.end(), interval.getMin(),
			[](const auto& p, CHARSET_TYPE c) { return p.character < c; });
		for (; pair != pairs.end() && pair->character <= interval.getMax(); ++pair)
		{
			const auto c = pair->equivalent;
			if (c < interval.getMin() || c > interval.getMax())
				set.addInterval(Interval(c, c));
		}
	}
}
