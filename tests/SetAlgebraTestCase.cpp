// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

// Systematic check of the character-set algebra (NanoLexer/LexerTreeNode.h): every operation of every class, with
// every class as the other operand, against a reference computed character by character.
// .scratch/generator-errors/issues/10-set-algebra-operations-are-wrong.md
//
// A set is piecewise constant between the bounds of its intervals: membership can change only between b-1 and b for a
// lower bound b, or between b and b+1 for an upper bound b. So checking every bound, its neighbours, 0 and MAX_CHAR of
// the operands and of the result checks every code point.

#include "../NanoLexer/LexerTreeNode.h"
#include "setHelpers.h"

#include <gtest\gtest.h>

#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace RegularExpression;
using namespace SetTestHelpers;

namespace {

    constexpr long MAXC = (long)MAX_CHAR;

    using IntervalList = std::vector<Interval>;

    void addBounds(std::set<long>& points, const Set* set) {
        auto add = [&](const Interval& interval) {
            for (long p : { (long)interval.getMin() - 1, (long)interval.getMin(), (long)interval.getMax(), (long)interval.getMax() + 1 })
                if (0 <= p && p <= MAXC)
                    points.insert(p);
        };
        if (auto* interval = dynamic_cast<const Interval*>(set))
            add(*interval);
        else if (auto* multi = dynamic_cast<const MultiInterval*>(set))
            for (const auto& i : multi->getIntervals())
                add(i);
        else if (auto* anti = dynamic_cast<const MultiAntiInterval*>(set))
            for (const auto& i : anti->getIntervals())
                add(i);
    }

    std::set<long> probesOf(std::initializer_list<const Set*> sets) {
        std::set<long> points{ 0, MAXC };
        for (auto set : sets)
            addBounds(points, set);
        return points;
    }

    std::string charName(long c) {
        if (c == MAXC)
            return "MAX";
        if (c > MAXC - 100)
            return "MAX-" + std::to_string(MAXC - c);
        return std::to_string(c);
    }

    // the members, as the list of the maximal intervals of members, given the predicate on the probe points
    std::string describe(const std::set<long>& probes, const std::function<bool(long)>& member) {
        // membership is constant from a probe point to the next one (excluded)
        std::string str = "{";
        long start = -1, end = -1;
        auto flush = [&]() {
            if (start < 0)
                return;
            if (str.size() > 1)
                str += ",";
            str += start == end ? charName(start) : "[" + charName(start) + "-" + charName(end) + "]";
            start = -1;
        };
        std::vector<long> points(probes.begin(), probes.end());
        for (size_t i = 0; i < points.size(); i++) {
            long segmentEnd = i + 1 < points.size() ? points[i + 1] - 1 : MAXC;
            if (member(points[i])) {
                if (start < 0)
                    start = points[i];
                end = segmentEnd;
            }
            else
                flush();
        }
        flush();
        return str + "}";
    }

    std::string describe(const Set* set) {
        if (set == nullptr)
            return "null";
        return describe(probesOf({ set }), [&](long c) { return isMember(set, c); });
    }

    std::string className(const Set* set) {
        if (set == nullptr)
            return "null";
        if (set == EmptySet::get())
            return "EmptySet";
        if (set == WholeSet::get())
            return "WholeSet";
        if (dynamic_cast<const Interval*>(set))
            return "Interval";
        if (dynamic_cast<const MultiInterval*>(set))
            return "MultiInterval";
        if (dynamic_cast<const MultiAntiInterval*>(set))
            return "MultiAntiInterval";
        return "?";
    }

    // one operand of the tests: built in the test's arena
    struct Operand {
        std::string name;
        std::function<const Set* (Arena&)> make;
    };

    Operand interval(const std::string& name, long min, long max) {
        return { name, [=](Arena& arena) -> const Set* { return arena.make<Interval>((CHARSET_TYPE)min, (CHARSET_TYPE)max); } };
    }

    Operand multi(const std::string& name, IntervalList intervals) {
        return { name, [=](Arena& arena) -> const Set* { return multiOf(arena, intervals); } };
    }

    Operand anti(const std::string& name, IntervalList intervals) {
        return { name, [=](Arena& arena) -> const Set* { return antiOf(arena, intervals); } };
    }

    // well-formed operands of each class: normalized, neither empty nor whole unless EmptySet / WholeSet
    std::vector<Operand> operands() {
        return {
            { "Empty", [](Arena&) -> const Set* { return EmptySet::get(); } },
            { "Whole", [](Arena&) -> const Set* { return WholeSet::get(); } },

            interval("I_10_20", 10, 20),
            interval("I_15", 15, 15),
            interval("I_21_30", 21, 30),            // adjacent to [10-20]
            interval("I_5_12", 5, 12),
            interval("I_0_5", 0, 5),
            interval("I_0", 0, 0),
            interval("I_MAXm5_MAX", MAXC - 5, MAXC),
            interval("I_MAX", MAXC, MAXC),
            interval("I_0_MAX", 0, MAXC),

            multi("M_5_12__30_35", { {5, 12}, {30, 35} }),
            multi("M_1_5__7_9", { {1, 5}, {7, 9} }),
            multi("M_10_20", { {10, 20} }),           // a single interval
            multi("M_0_9__21_MAX", { {0, 9}, {21, MAXC} }),    // the members of not [10-20]
            multi("M_0_3__MAXm3_MAX", { {0, 3}, {MAXC - 3, MAXC} }),
            multi("M_12_14__50_55", { {12, 14}, {50, 55} }),

            anti("A_10_20", { {10, 20} }),
            anti("A_15_30", { {15, 30} }),
            anti("A_30_40", { {30, 40} }),
            anti("A_10_20__30_40", { {10, 20}, {30, 40} }),
            anti("A_0_5", { {0, 5} }),
            anti("A_MAXm5_MAX", { {MAXC - 5, MAXC} }),
            anti("A_0_3__MAXm3_MAX", { {0, 3}, {MAXC - 3, MAXC} }),
            anti("A_1_MAX", { {1, MAXC} }),          // only 0
            anti("A_5_12__30_35", { {5, 12}, {30, 35} }),
        };
    }

    enum class Op { Intersect, Union, Substract };

    std::string opName(Op op) {
        switch (op) {
        case Op::Intersect: return "intersectWith";
        case Op::Union: return "unionWith";
        default: return "substract";
        }
    }

    bool reference(Op op, bool a, bool b) {
        switch (op) {
        case Op::Intersect: return a && b;
        case Op::Union: return a || b;
        default: return a && !b;
        }
    }

    const Set* apply(Op op, const Set* a, const Set* b, Arena& arena) {
        switch (op) {
        case Op::Intersect: return a->intersectWith(b, arena);
        case Op::Union: return a->unionWith(b, arena);
        default: return a->substract(b, arena);
        }
    }

    struct BinaryCase {
        Op op;
        Operand a, b;
    };

    std::vector<BinaryCase> binaryCases() {
        std::vector<BinaryCase> cases;
        for (Op op : { Op::Intersect, Op::Union, Op::Substract })
            for (const auto& a : operands())
                for (const auto& b : operands())
                    cases.push_back({ op, a, b });
        return cases;
    }

    // the invariants of a result, for the set of characters it holds: empty only as EmptySet, normalized intervals
    std::string invariantViolation(const Set* set) {
        auto normalized = [](const std::pmr::set<Interval>& intervals) -> std::string {
            long previousMax = -2;
            for (const auto& i : intervals) {
                if (i.getMin() > i.getMax())
                    return "interval with min > max";
                if ((long)i.getMin() <= previousMax + 1)
                    return "overlapping or adjacent intervals";
                previousMax = i.getMax();
            }
            return "";
        };
        if (auto* multi = dynamic_cast<const MultiInterval*>(set)) {
            if (multi->getIntervals().empty())
                return "empty MultiInterval (not EmptySet)";
            return normalized(multi->getIntervals());
        }
        if (auto* anti = dynamic_cast<const MultiAntiInterval*>(set)) {
            if (anti->getIntervals().empty())
                return "MultiAntiInterval excluding nothing (not WholeSet)";
            auto n = normalized(anti->getIntervals());
            if (!n.empty())
                return n;
            if (anti->getIntervals().size() == 1 && anti->getIntervals().begin()->getMin() == 0 && anti->getIntervals().begin()->getMax() == MAX_CHAR)
                return "MultiAntiInterval excluding everything (not EmptySet)";
            return "";
        }
        if (auto* interval = dynamic_cast<const Interval*>(set))
            if (interval->getMin() > interval->getMax())
                return "interval with min > max";
        return "";
    }

    std::string snapshot(const Set* set) {
        return className(set) + " " + set->toDebugString();
    }
}

// The members of the result of every binary operation.

class SetAlgebraBinary : public ::testing::TestWithParam<BinaryCase> {};

TEST_P(SetAlgebraBinary, Members) {
    const auto& param = GetParam();
    Arena arena;
    const Set* a = param.a.make(arena);
    const Set* b = param.b.make(arena);
    std::string beforeA = snapshot(a), beforeB = snapshot(b);

    const Set* result = apply(param.op, a, b, arena);

    ASSERT_NE(result, nullptr) << param.a.name << " " << opName(param.op) << " " << param.b.name << " returns null";
    auto probes = probesOf({ a, b, result });
    std::string expected = describe(probes, [&](long c) { return reference(param.op, isMember(a, c), isMember(b, c)); });
    std::string actual = describe(probes, [&](long c) { return isMember(result, c); });
    EXPECT_EQ(expected, actual) << describe(a) << " " << opName(param.op) << " " << describe(b)
        << " returns the " << className(result) << " " << result->toDebugString();
    EXPECT_EQ(beforeA, snapshot(a)) << "the operation modified its left operand";
    EXPECT_EQ(beforeB, snapshot(b)) << "the operation modified its right operand";
}

// The representation of a correct result: no empty MultiInterval, normalized intervals.

TEST_P(SetAlgebraBinary, Invariants) {
    const auto& param = GetParam();
    Arena arena;
    const Set* result = apply(param.op, param.a.make(arena), param.b.make(arena), arena);
    ASSERT_NE(result, nullptr);
    EXPECT_EQ("", invariantViolation(result)) << "the " << className(result) << " " << result->toDebugString();
}

INSTANTIATE_TEST_SUITE_P(SetTests, SetAlgebraBinary, ::testing::ValuesIn(binaryCases()),
    [](const ::testing::TestParamInfo<BinaryCase>& info) {
        return opName(info.param.op) + "_" + info.param.a.name + "_" + info.param.b.name;
    });

// reverse, clone and operator== on every operand.

class SetAlgebraUnary : public ::testing::TestWithParam<Operand> {};

TEST_P(SetAlgebraUnary, Reverse) {
    Arena arena;
    const Set* a = GetParam().make(arena);
    std::string before = snapshot(a);
    const Set* result = a->reverse(arena);
    ASSERT_NE(result, nullptr);
    auto probes = probesOf({ a, result });
    EXPECT_EQ(describe(probes, [&](long c) { return !isMember(a, c); }), describe(probes, [&](long c) { return isMember(result, c); }))
        << "reverse of " << describe(a) << " returns the " << className(result) << " " << result->toDebugString();
    EXPECT_EQ(before, snapshot(a));
    EXPECT_EQ("", invariantViolation(result)) << "the " << className(result) << " " << result->toDebugString();
}

TEST_P(SetAlgebraUnary, Clone) {
    Arena arena;
    const Set* a = GetParam().make(arena);
    const Set* result = a->clone(arena);
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(snapshot(a), snapshot(result));
    EXPECT_TRUE(*a == *result) << "a clone differs from its original";
    if (a != EmptySet::get() && a != WholeSet::get())
        EXPECT_NE(a, result) << "clone returns its original";
}

TEST_P(SetAlgebraUnary, EqualsItself) {
    Arena arena;
    const Set* a = GetParam().make(arena);
    EXPECT_TRUE(*a == *a);
}

INSTANTIATE_TEST_SUITE_P(SetTests, SetAlgebraUnary, ::testing::ValuesIn(operands()),
    [](const ::testing::TestParamInfo<Operand>& info) { return info.param.name; });

// operator== on every pair: sound (equal sets hold the same characters) and symmetric. It compares the characters
// held, whatever the classes: the pairs of different classes holding the same characters are checked apart.

TEST(SetTests, SetAlgebraEqualityIsSoundAndSymmetric) {
    Arena arena;
    auto all = operands();
    for (const auto& oa : all) {
        for (const auto& ob : all) {
            const Set* a = oa.make(arena);
            const Set* b = ob.make(arena);
            auto probes = probesOf({ a, b });
            bool sameMembers = describe(probes, [&](long c) { return isMember(a, c); }) == describe(probes, [&](long c) { return isMember(b, c); });
            bool equal = *a == *b;
            EXPECT_EQ(equal, *b == *a) << oa.name << " == " << ob.name << " is not symmetric";
            if (equal)
                EXPECT_TRUE(sameMembers) << oa.name << " == " << ob.name << " but they hold different characters";
        }
    }
}

TEST(SetTests, SetAlgebraEqualityOfSameMembers) {
    // the same characters in two representations
    Arena arena;
    struct Pair { const char* name; const Set* a; const Set* b; };
    Pair pairs[] = {
        { "Interval / single-interval MultiInterval", arena.make<Interval>(10, 20), multiOf(arena, { {10, 20} }) },
        { "MultiAntiInterval / MultiInterval", antiOf(arena, { {10, 20} }), multiOf(arena, { {0, 9}, {21, MAXC} }) },
        { "MultiAntiInterval / Interval", antiOf(arena, { {0, 9} }), arena.make<Interval>(10, (CHARSET_TYPE)MAXC) },
        { "WholeSet / Interval [0-MAX]", WholeSet::get(), arena.make<Interval>(0, (CHARSET_TYPE)MAXC) },
        { "WholeSet / MultiAntiInterval excluding nothing", WholeSet::get(), arena.make<MultiAntiInterval>(arena) },
        { "EmptySet / empty MultiInterval", EmptySet::get(), arena.make<MultiInterval>(arena) },
        { "EmptySet / MultiAntiInterval excluding everything", EmptySet::get(), antiOf(arena, { {0, MAXC} }) },
    };
    for (const auto& p : pairs) {
        EXPECT_TRUE(*p.a == *p.b) << p.name << ": not equal";
        EXPECT_TRUE(*p.b == *p.a) << p.name << " (reversed): not equal";
    }
}

// The non-virtual helpers, on every pair of intervals whose bounds are in a small grid around 0 and MAX_CHAR.

namespace {
    std::vector<Interval> gridIntervals() {
        std::vector<long> bounds{ 0, 1, 2, 3, 4, 5, 6, MAXC - 2, MAXC - 1, MAXC };
        std::vector<Interval> intervals;
        for (size_t i = 0; i < bounds.size(); i++)
            for (size_t j = i; j < bounds.size(); j++)
                intervals.emplace_back((CHARSET_TYPE)bounds[i], (CHARSET_TYPE)bounds[j]);
        return intervals;
    }

    std::string name(const Interval& i) {
        return "[" + charName(i.getMin()) + "-" + charName(i.getMax()) + "]";
    }

    bool in(const Interval& i, long c) {
        return i.getMin() <= c && c <= (long)i.getMax();
    }
}

TEST(SetTests, SetAlgebraIntervalHelpers) {
    auto grid = gridIntervals();
    for (const auto& x : grid) {
        for (const auto& y : grid) {
            Arena arena;
            auto probes = probesOf({ &x, &y });
            auto expectedOf = [&](auto member) { return describe(probes, member); };
            std::string pair = name(x) + " " + name(y);

            bool expectIntersects = false;
            for (long c : probes)
                expectIntersects |= in(x, c) && in(y, c);
            EXPECT_EQ(expectIntersects, x.intersects(y)) << "intersects " << pair;

            // mergeWith: true iff the union is one interval
            bool oneInterval = expectIntersects || (long)x.getMax() + 1 == (long)y.getMin() || (long)y.getMax() + 1 == (long)x.getMin();
            Interval merged(0, 0);
            bool merges = x.mergeWith(y, merged);
            EXPECT_EQ(oneInterval, merges) << "mergeWith " << pair;
            if (merges && oneInterval)
                EXPECT_EQ(expectedOf([&](long c) { return in(x, c) || in(y, c); }), describe(&merged)) << "mergeWith " << pair;

            const Set* inter = x.intersectWith(y, arena);
            ASSERT_NE(inter, nullptr) << "intersectWith(Interval) " << pair;
            EXPECT_EQ(!expectIntersects, inter == EmptySet::get()) << "intersectWith(Interval) " << pair;
            EXPECT_EQ(expectedOf([&](long c) { return in(x, c) && in(y, c); }), describe(inter)) << "intersectWith(Interval) " << pair;
            EXPECT_EQ("", invariantViolation(inter)) << "intersectWith(Interval) " << pair;

            const Set* uni = x.unionWith(y, arena);
            EXPECT_EQ(expectedOf([&](long c) { return in(x, c) || in(y, c); }), describe(uni)) << "unionWith(Interval) " << pair;
            EXPECT_EQ("", invariantViolation(uni)) << "unionWith(Interval) " << pair;

            const Set* sub = x.substract(y, arena);
            EXPECT_EQ(expectedOf([&](long c) { return in(x, c) && !in(y, c); }), describe(sub)) << "substract(Interval) " << pair;
            EXPECT_EQ("", invariantViolation(sub)) << "substract(Interval) " << pair;
        }
    }
}

TEST(SetTests, SetAlgebraMultiIntervalHelpers) {
    auto grid = gridIntervals();
    for (const auto& x : grid) {
        for (const auto& y : grid) {
            for (const auto& z : grid) {
                Arena arena;
                // addInterval in this order: merging of overlapping and adjacent intervals, whatever the order
                auto m = arena.make<MultiInterval>(arena);
                m->addInterval(x);
                m->addInterval(y);
                std::string triple = name(x) + " " + name(y) + " " + name(z);
                auto probes = probesOf({ &x, &y, &z });
                EXPECT_EQ(describe(probes, [&](long c) { return in(x, c) || in(y, c); }), describe(probes, [&](long c) { return isMember(m, c); }))
                    << "addInterval " << triple;
                EXPECT_EQ("", invariantViolation(m)) << "addInterval " << triple << ": " << m->toDebugString();

                const Set* inter = m->intersectWith(z, arena);
                ASSERT_NE(inter, nullptr) << "MultiInterval::intersectWith(Interval) " << triple;
                EXPECT_EQ(describe(probes, [&](long c) { return (in(x, c) || in(y, c)) && in(z, c); }), describe(probes, [&](long c) { return isMember(inter, c); }))
                    << "MultiInterval::intersectWith(Interval) " << triple;
                EXPECT_EQ("", invariantViolation(inter)) << "MultiInterval::intersectWith(Interval) " << triple;

                const Set* uni = m->unionWith(z, arena);
                ASSERT_NE(uni, nullptr);
                EXPECT_EQ(describe(probes, [&](long c) { return in(x, c) || in(y, c) || in(z, c); }), describe(probes, [&](long c) { return isMember(uni, c); }))
                    << "MultiInterval::unionWith(Interval) " << triple;
                EXPECT_EQ("", invariantViolation(uni)) << "MultiInterval::unionWith(Interval) " << triple;

                // the same with a MultiAntiInterval excluding x and y
                auto anti = arena.make<MultiAntiInterval>(arena);
                anti->addInterval(x);
                anti->addInterval(y);
                EXPECT_EQ(describe(probes, [&](long c) { return !in(x, c) && !in(y, c); }), describe(probes, [&](long c) { return isMember(anti, c); }))
                    << "MultiAntiInterval::addInterval " << triple;
                long previousMax = -2;
                for (const auto& i : anti->getIntervals()) {
                    EXPECT_GT((long)i.getMin(), previousMax + 1) << "MultiAntiInterval::addInterval " << triple << ": " << anti->toDebugString();
                    previousMax = i.getMax();
                }

                const Set* antiInter = anti->intersectWith(z, arena);
                ASSERT_NE(antiInter, nullptr) << "MultiAntiInterval::intersectWith(Interval) " << triple;
                EXPECT_EQ(describe(probes, [&](long c) { return !in(x, c) && !in(y, c) && in(z, c); }), describe(probes, [&](long c) { return isMember(antiInter, c); }))
                    << "MultiAntiInterval::intersectWith(Interval) " << triple;
                EXPECT_EQ("", invariantViolation(antiInter)) << "MultiAntiInterval::intersectWith(Interval) " << triple;

                const Set* antiUni = anti->unionWith(z, arena);
                ASSERT_NE(antiUni, nullptr) << "MultiAntiInterval::unionWith(Interval) " << triple;
                EXPECT_EQ(describe(probes, [&](long c) { return (!in(x, c) && !in(y, c)) || in(z, c); }), describe(probes, [&](long c) { return isMember(antiUni, c); }))
                    << "MultiAntiInterval::unionWith(Interval) " << triple;
                EXPECT_EQ("", invariantViolation(antiUni)) << "MultiAntiInterval::unionWith(Interval) " << triple << ": " << className(antiUni) << " " << antiUni->toDebugString();

                const MultiInterval* asMulti = anti->toMultiInterval(arena);
                EXPECT_EQ(describe(probes, [&](long c) { return !in(x, c) && !in(y, c); }), describe(probes, [&](long c) { return isMember(asMulti, c); }))
                    << "MultiAntiInterval::toMultiInterval " << triple;
                long prev = -2;
                for (const auto& i : asMulti->getIntervals()) {
                    EXPECT_GT((long)i.getMin(), prev + 1) << "MultiAntiInterval::toMultiInterval " << triple;
                    prev = i.getMax();
                }
            }
        }
    }
}

TEST(SetTests, SetAlgebraConvertToInterval) {
    Arena arena;
    Interval i(10, 20);
    EXPECT_EQ(&i, Set::convertToInterval(&i, arena));
    auto single = Set::convertToInterval(multiOf(arena, { {10, 20} }), arena);
    ASSERT_NE(single, nullptr);
    EXPECT_EQ(Interval(10, 20), *single);
    EXPECT_EQ(nullptr, Set::convertToInterval(multiOf(arena, { {1, 5}, {7, 9} }), arena));
    EXPECT_EQ(nullptr, Set::convertToInterval(antiOf(arena, { {10, 20} }), arena));
    EXPECT_EQ(nullptr, Set::convertToInterval(EmptySet::get(), arena));
    EXPECT_EQ(nullptr, Set::convertToInterval(WholeSet::get(), arena));
}
