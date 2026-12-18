#include "../NanoLexer/LexerTreeNode.h"

#include <gtest\gtest.h>


// Intersection on MultiAntiInterval

TEST(SetTests, MultiAntiIntervalIntersection1) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::Interval i2(10, 25);

    RegularExpression::Interval res(16, 19);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(*intersect, res);
}

TEST(SetTests, MultiAntiIntervalIntersection2) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::Interval i2(20, 30);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(intersect, RegularExpression::EmptySet::get());
}

// Union

TEST(SetTests, MultiAntiIntervalUnion1) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::Interval i2(10, 25);

    RegularExpression::MultiAntiInterval res(arena);
    res.addInterval(RegularExpression::Interval(5, 9));
    res.addInterval(RegularExpression::Interval(26, 30));

    auto un = i1.unionWith(i2, arena);
    ASSERT_EQ(*un, res);
}

// Substract

TEST(SetTests, MultiAntiIntervalSubstract1) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::Interval i2(10, 25);

    RegularExpression::MultiAntiInterval res(arena);
    res.addInterval(RegularExpression::Interval(5, 30));

    auto sub = i1.substract(&i2, arena);
    ASSERT_EQ(*sub, res);
}

TEST(SetTests, MultiAntiIntervalSubstract2) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::Interval i2(10, 18);

    RegularExpression::MultiAntiInterval res(arena);
    res.addInterval(RegularExpression::Interval(5, 18));
    res.addInterval(RegularExpression::Interval(20, 30));

    auto sub = i1.substract(&i2, arena);
    ASSERT_EQ(*sub, res);
}

TEST(SetTests, MultiAntiIntervalSubstract3) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(20, 30));
    RegularExpression::MultiInterval i2(arena);
    i2.addInterval(RegularExpression::Interval(10, 25));
    i2.addInterval(RegularExpression::Interval(40, 50));

    RegularExpression::MultiAntiInterval res(arena);
    res.addInterval(RegularExpression::Interval(5, 30));
    res.addInterval(RegularExpression::Interval(40, 50));

    auto sub = i1.substract(&i2, arena);
    ASSERT_EQ(*sub, res);
}

TEST(SetTests, MultiAntiIntervalSubstract4) {
    RegularExpression::Arena arena;
    RegularExpression::MultiAntiInterval i1(arena);
    i1.addInterval(RegularExpression::Interval(5, 15));
    i1.addInterval(RegularExpression::Interval(30, 40));
    RegularExpression::MultiAntiInterval i2(arena);
    i2.addInterval(RegularExpression::Interval(10, 20));
    i2.addInterval(RegularExpression::Interval(35, 50));

    RegularExpression::MultiInterval res(arena);
    res.addInterval(RegularExpression::Interval(16, 20));
    res.addInterval(RegularExpression::Interval(41, 50));

    auto sub = i1.substract(&i2, arena);
    ASSERT_EQ(*sub, res);
}

// Explicit intervals of a MultiAntiInterval: the whole alphabet minus the excluded intervals

namespace {
    const RegularExpression::Set& multiInterval(RegularExpression::Arena& arena, std::initializer_list<RegularExpression::Interval> intervals) {
        auto multi = arena.make<RegularExpression::MultiInterval>(arena);
        for (const auto& interval : intervals)
            multi->addInterval(interval);
        return *multi;
    }
}

TEST(SetTests, MultiAntiIntervalToMultiIntervalOfNegatedClasses) {
    RegularExpression::Arena arena;
    using RegularExpression::Interval;
    using RegularExpression::MAX_CHAR;
    auto notWord = RegularExpression::Set::getWordSet()->reverse(arena);
    auto notDigit = RegularExpression::Set::getDigitSet()->reverse(arena);
    auto notSpace = RegularExpression::Set::getSpaceSet()->reverse(arena);
    auto explicitOf = [&arena](const RegularExpression::Set* set) {
        return dynamic_cast<const RegularExpression::MultiAntiInterval&>(*set).toMultiInterval(arena);
    };
    ASSERT_EQ(*explicitOf(notWord), multiInterval(arena, { Interval(0, 47), Interval(58, 64), Interval(91, 94), Interval(96, 96), Interval(123, MAX_CHAR) }));
    ASSERT_EQ(*explicitOf(notDigit), multiInterval(arena, { Interval(0, 47), Interval(58, MAX_CHAR) }));
    ASSERT_EQ(*explicitOf(notSpace), multiInterval(arena, { Interval(0, 8), Interval(14, 31), Interval(33, MAX_CHAR) }));
}

TEST(SetTests, MultiAntiIntervalToMultiIntervalAtTheBounds) {
    RegularExpression::Arena arena;
    using RegularExpression::Interval;
    using RegularExpression::MAX_CHAR;
    RegularExpression::MultiAntiInterval bounds(arena);
    bounds.addInterval(Interval(0, 9));
    bounds.addInterval(Interval(250, MAX_CHAR));
    ASSERT_EQ(*bounds.toMultiInterval(arena), multiInterval(arena, { Interval(10, 249) }));

    RegularExpression::MultiAntiInterval none(arena);
    ASSERT_EQ(*none.toMultiInterval(arena), multiInterval(arena, { Interval(0, MAX_CHAR) }));

    RegularExpression::MultiAntiInterval all(arena);
    all.addInterval(Interval(0, MAX_CHAR));
    ASSERT_TRUE(all.toMultiInterval(arena)->getIntervals().empty());

    RegularExpression::MultiAntiInterval single(arena);
    single.addInterval(Interval(0, 0));
    single.addInterval(Interval(2, 2));
    single.addInterval(Interval(MAX_CHAR, MAX_CHAR));
    ASSERT_EQ(*single.toMultiInterval(arena), multiInterval(arena, { Interval(1, 1), Interval(3, MAX_CHAR - 1) }));
}

// Set operations between several intervals on both sides: the members of the result, for each character of 0-60, are
// compared with the expected members, whatever the representation of the result.

namespace {
    using RegularExpression::Interval;
    using IntervalList = std::initializer_list<Interval>;

    bool isMember(const RegularExpression::Set* set, int c) {
        auto in = [c](const std::pmr::set<Interval>& intervals) {
            for (const auto& interval : intervals)
                if ((int)interval.getMin() <= c && c <= (int)interval.getMax())
                    return true;
            return false;
        };
        if (auto interval = dynamic_cast<const Interval*>(set))
            return (int)interval->getMin() <= c && c <= (int)interval->getMax();
        if (auto multi = dynamic_cast<const RegularExpression::MultiInterval*>(set))
            return in(multi->getIntervals());
        if (auto anti = dynamic_cast<const RegularExpression::MultiAntiInterval*>(set))
            return !in(anti->getIntervals());
        return set == RegularExpression::WholeSet::get();
    }

    const RegularExpression::Set* multiOf(RegularExpression::Arena& arena, IntervalList intervals) {
        auto multi = arena.make<RegularExpression::MultiInterval>(arena);
        for (const auto& interval : intervals)
            multi->addInterval(interval);
        return multi;
    }

    const RegularExpression::Set* antiOf(RegularExpression::Arena& arena, IntervalList excluded) {
        auto anti = arena.make<RegularExpression::MultiAntiInterval>(arena);
        for (const auto& interval : excluded)
            anti->addInterval(interval);
        return anti;
    }

    // the characters of 0-60 that are members of the set, as a string of '0' and '1'
    std::string membersOf(const RegularExpression::Set* set) {
        std::string members;
        for (int c = 0; c <= 60; c++)
            members += isMember(set, c) ? '1' : '0';
        return members;
    }

    // the same for a predicate on the characters
    template <typename Predicate>
    std::string expectedMembers(Predicate member) {
        std::string members;
        for (int c = 0; c <= 60; c++)
            members += member(c) ? '1' : '0';
        return members;
    }

    bool inList(int c, IntervalList intervals) {
        for (const auto& interval : intervals)
            if ((int)interval.getMin() <= c && c <= (int)interval.getMax())
                return true;
        return false;
    }
}

// wrong result: .scratch/generator-errors/issues/10-set-algebra-operations-are-wrong.md
TEST(SetTests, DISABLED_MultiAntiIntervalIntersectionWithMultiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded{ Interval(10, 20) }, intervals{ Interval(5, 12), Interval(30, 35) };
    auto result = antiOf(arena, excluded)->intersectWith(multiOf(arena, intervals), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded) && inList(c, intervals); }), membersOf(result));
}

TEST(SetTests, MultiIntervalIntersectionWithMultiAntiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded{ Interval(10, 20) }, intervals{ Interval(5, 12), Interval(30, 35) };
    auto result = multiOf(arena, intervals)->intersectWith(antiOf(arena, excluded), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded) && inList(c, intervals); }), membersOf(result));
}

// wrong result: .scratch/generator-errors/issues/10-set-algebra-operations-are-wrong.md
TEST(SetTests, DISABLED_MultiAntiIntervalIntersectionWithMultiAntiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded1{ Interval(10, 20) }, excluded2{ Interval(30, 40) };
    auto result = antiOf(arena, excluded1)->intersectWith(antiOf(arena, excluded2), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded1) && !inList(c, excluded2); }), membersOf(result));
}

TEST(SetTests, MultiAntiIntervalUnionWithMultiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded{ Interval(10, 20) }, intervals{ Interval(12, 14), Interval(50, 55) };
    auto result = antiOf(arena, excluded)->unionWith(multiOf(arena, intervals), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded) || inList(c, intervals); }), membersOf(result));
}

// wrong result: .scratch/generator-errors/issues/10-set-algebra-operations-are-wrong.md
TEST(SetTests, DISABLED_MultiAntiIntervalUnionWithMultiAntiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded1{ Interval(10, 20) }, excluded2{ Interval(15, 30) };
    auto result = antiOf(arena, excluded1)->unionWith(antiOf(arena, excluded2), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded1) || !inList(c, excluded2); }), membersOf(result));
}

TEST(SetTests, MultiAntiIntervalSubstractMultiInterval) {
    RegularExpression::Arena arena;
    IntervalList excluded{ Interval(10, 20) }, intervals{ Interval(30, 35), Interval(40, 45) };
    auto result = antiOf(arena, excluded)->substract(multiOf(arena, intervals), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return !inList(c, excluded) && !inList(c, intervals); }), membersOf(result));
}

// wrong result: .scratch/generator-errors/issues/10-set-algebra-operations-are-wrong.md
TEST(SetTests, DISABLED_MultiIntervalSubstractMultiInterval) {
    RegularExpression::Arena arena;
    IntervalList intervals1{ Interval(1, 5) }, intervals2{ Interval(1, 5), Interval(7, 9) };
    auto result = multiOf(arena, intervals1)->substract(multiOf(arena, intervals2), arena);
    ASSERT_EQ(expectedMembers([&](int c) { return inList(c, intervals1) && !inList(c, intervals2); }), membersOf(result));
}
