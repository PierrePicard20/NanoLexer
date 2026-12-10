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
    auto notWord = RegularExpression::Set::getWordSet()->reverse(arena);
    auto notDigit = RegularExpression::Set::getDigitSet()->reverse(arena);
    auto notSpace = RegularExpression::Set::getSpaceSet()->reverse(arena);
    auto explicitOf = [&arena](const RegularExpression::Set* set) {
        return dynamic_cast<const RegularExpression::MultiAntiInterval&>(*set).toMultiInterval(arena);
    };
    ASSERT_EQ(*explicitOf(notWord), multiInterval(arena, { Interval(0, 47), Interval(58, 64), Interval(91, 94), Interval(96, 96), Interval(123, 255) }));
    ASSERT_EQ(*explicitOf(notDigit), multiInterval(arena, { Interval(0, 47), Interval(58, 255) }));
    ASSERT_EQ(*explicitOf(notSpace), multiInterval(arena, { Interval(0, 8), Interval(14, 31), Interval(33, 255) }));
}

TEST(SetTests, MultiAntiIntervalToMultiIntervalAtTheBounds) {
    RegularExpression::Arena arena;
    using RegularExpression::Interval;
    RegularExpression::MultiAntiInterval bounds(arena);
    bounds.addInterval(Interval(0, 9));
    bounds.addInterval(Interval(250, 255));
    ASSERT_EQ(*bounds.toMultiInterval(arena), multiInterval(arena, { Interval(10, 249) }));

    RegularExpression::MultiAntiInterval none(arena);
    ASSERT_EQ(*none.toMultiInterval(arena), multiInterval(arena, { Interval(0, 255) }));

    RegularExpression::MultiAntiInterval all(arena);
    all.addInterval(Interval(0, 255));
    ASSERT_TRUE(all.toMultiInterval(arena)->getIntervals().empty());

    RegularExpression::MultiAntiInterval single(arena);
    single.addInterval(Interval(0, 0));
    single.addInterval(Interval(2, 2));
    single.addInterval(Interval(255, 255));
    ASSERT_EQ(*single.toMultiInterval(arena), multiInterval(arena, { Interval(1, 1), Interval(3, 254) }));
}
