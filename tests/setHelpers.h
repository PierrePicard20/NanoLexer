// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// Helpers of the character-set algebra tests: build sets in a test's arena, and test the membership of a character
// whatever the class of the set.

#include "../NanoLexer/LexerTreeNode.h"

#include <vector>

namespace SetTestHelpers
{
    inline bool isMember(const RegularExpression::Set* set, long c)
    {
        using namespace RegularExpression;
        auto in = [c](const std::pmr::set<Interval>& intervals) {
            for (const auto& interval : intervals)
                if ((long)interval.getMin() <= c && c <= (long)interval.getMax())
                    return true;
            return false;
        };
        if (auto interval = dynamic_cast<const Interval*>(set))
            return (long)interval->getMin() <= c && c <= (long)interval->getMax();
        if (auto multi = dynamic_cast<const MultiInterval*>(set))
            return in(multi->getIntervals());
        if (auto anti = dynamic_cast<const MultiAntiInterval*>(set))
            return !in(anti->getIntervals());
        return set == WholeSet::get();   // otherwise the EmptySet: no member
    }

    // a MultiInterval of 'arena' holding the intervals (merged by addInterval), as a Set: two MultiInterval compared with
    // == would find operator==(const Set&) and its C++20 reversed form equally good
    inline const RegularExpression::Set* multiOf(RegularExpression::Arena& arena, const std::vector<RegularExpression::Interval>& intervals)
    {
        auto multi = arena.make<RegularExpression::MultiInterval>(arena);
        for (const auto& interval : intervals)
            multi->addInterval(interval);
        return multi;
    }

    // a MultiAntiInterval of 'arena' excluding the intervals (merged by addInterval)
    inline const RegularExpression::Set* antiOf(RegularExpression::Arena& arena, const std::vector<RegularExpression::Interval>& excluded)
    {
        auto anti = arena.make<RegularExpression::MultiAntiInterval>(arena);
        for (const auto& interval : excluded)
            anti->addInterval(interval);
        return anti;
    }
}
