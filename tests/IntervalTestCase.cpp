// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../NanoLexer/LexerTreeNode.h"

#include <gtest\gtest.h>

// Intersection on Interval

TEST(SetTests, IntervalIntersection1) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(15, 25);
    RegularExpression::Interval res(15, 20);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(*intersect, res);

    intersect = i2.intersectWith(i1, arena);
    ASSERT_EQ(*intersect, res);
}

TEST(SetTests, IntervalIntersection2) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(30, 40);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(intersect, RegularExpression::EmptySet::get());

    intersect = i2.intersectWith(i1, arena);
    ASSERT_EQ(intersect, RegularExpression::EmptySet::get());
}

TEST(SetTests, IntervalIntersection3) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(5, 40);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(*intersect, i1);

    intersect = i2.intersectWith(i1, arena);
    ASSERT_EQ(*intersect, i1);
}

TEST(SetTests, IntervalIntersection4) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(21, 40);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(intersect, RegularExpression::EmptySet::get());

    intersect = i2.intersectWith(i1, arena);
    ASSERT_EQ(intersect, RegularExpression::EmptySet::get());
}

TEST(SetTests, IntervalIntersection5) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(20, 40);
    RegularExpression::Interval res(20, 20);

    auto intersect = i1.intersectWith(i2, arena);
    ASSERT_EQ(*intersect, res);

    intersect = i2.intersectWith(i1, arena);
    ASSERT_EQ(*intersect, res);
}

// Union on Interval

TEST(SetTests, IntervalUnion1) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(20, 40);
    RegularExpression::Interval res(10, 40);

    auto uni = i1.unionWith(i2, arena);
    ASSERT_EQ(*uni, res);
}

TEST(SetTests, IntervalUnion2) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(30, 40);

    RegularExpression::MultiInterval res(arena);
    res.addInterval(i1);
    res.addInterval(i2);

    auto uni = i1.unionWith(i2, arena);
    ASSERT_EQ(*uni, res);
}

TEST(SetTests, IntervalUnion3) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(10, 20);
    RegularExpression::Interval i2(15, 30);
    RegularExpression::Interval res(10, 30);

    auto uni = i1.unionWith(i2, arena);
    ASSERT_EQ(*uni, res);
}

// Substract

TEST(SetTests, IntervalSubstract1) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(5, 15);
    RegularExpression::Interval i2(10, 25);

    RegularExpression::Interval res(5, 9);

    auto sub = i1.substract(i2, arena);
    ASSERT_EQ(*sub, res);
}

TEST(SetTests, IntervalSubstract2) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(5, 15);
    RegularExpression::Interval i2(20, 25);

    auto sub = i1.substract(i2, arena);
    ASSERT_EQ(*sub, i1);
}

TEST(SetTests, IntervalSubstract3) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(5, 15);
    RegularExpression::Interval i2(5, 25);

    auto sub = i1.substract(i2, arena);
    ASSERT_EQ(sub, RegularExpression::EmptySet::get());
}

TEST(SetTests, IntervalSubstract4) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(5, 15);
    RegularExpression::Interval i2(15, 25);

    RegularExpression::Interval res(5, 14);

    auto sub = i1.substract(i2, arena);
    ASSERT_EQ(*sub, res);
}

TEST(SetTests, IntervalSubstract5) {
    RegularExpression::Arena arena;
    RegularExpression::Interval i1(5, 15);
    RegularExpression::Interval i2(15, 25);

    RegularExpression::Interval res(16, 25);

    auto sub = i2.substract(i1, arena);
    ASSERT_EQ(*sub, res);
}
