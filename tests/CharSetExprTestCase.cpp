// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest\gtest.h>
#include "LexerFixture.h"

TEST_F(LexerFixture, Digits) {
    strings exprRegs{ "\\d" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:['0'-'9']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Spaces) {
    strings exprRegs{ "\\s" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['\t'-'\r'],' '}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Words) {
    strings exprRegs{ "\\w" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['0'-'9'],['A'-'Z'],'_',['a'-'z']}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, NotDigits) {
    strings exprRegs{ "\\D" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:}['0'-'9']{->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, NotSpaces) {
    strings exprRegs{ "\\S" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:}['\t'-'\r'],' '{->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, NotWords) {
    strings exprRegs{ "\\W" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:}['0'-'9'],['A'-'Z'],'_',['a'-'z']{->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Digits2) {
    strings exprRegs{ "[:digit:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:['0'-'9']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Spaces2) {
    strings exprRegs{ "[:space:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['\t'-'\r'],' '}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, HexaDigits) {
    strings exprRegs{ "[:xdigit:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['0'-'9'],['A'-'F'],['a'-'f']}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Blank) {
    strings exprRegs{ "[:blank:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{'\t',' '}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Alnum) {
    strings exprRegs{ "[:alnum:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['0'-'9'],['A'-'Z'],['a'-'z']}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Lower) {
    strings exprRegs{ "[:lower:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:['a'-'z']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Upper) {
    strings exprRegs{ "[:upper:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:['A'-'Z']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Cntrl) {
    strings exprRegs{ "[:cntrl:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{[0-31],127}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Print) {
    strings exprRegs{ "[:print:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:[' '-'~']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Graph) {
    strings exprRegs{ "[:graph:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:['!'-'~']->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

TEST_F(LexerFixture, Punct) {
    strings exprRegs{ "[:punct:]" };
    auto debugStr{ generateDebugStr(exprRegs) };

    auto expected =
        R"regexp(s0:{['!'-'/'],[':'-'@'],['['-'`'],['{'-'~']}->accept 1;
)regexp";
    ASSERT_EQ(debugStr, expected);
}

// A negated class in a character set stands for the same characters as outside it.
TEST_F(LexerFixture, NegatedClassInCharset) {
    ASSERT_EQ(generateDebugStr({ "\\W" }), generateDebugStr({ "[\\W]" }));
    ASSERT_EQ(generateDebugStr({ "\\S" }), generateDebugStr({ "[\\S]" }));
    ASSERT_EQ(generateDebugStr({ "\\D" }), generateDebugStr({ "[\\D]" }));
}

TEST_F(LexerFixture, NegatedClassInNegatedCharset) {
    ASSERT_EQ(generateDebugStr({ "\\w" }), generateDebugStr({ "[^\\W]" }));
    ASSERT_EQ(generateDebugStr({ "\\s" }), generateDebugStr({ "[^\\S]" }));
    ASSERT_EQ(generateDebugStr({ "\\d" }), generateDebugStr({ "[^\\D]" }));
}

// 'a' is not in \W: [a\W] adds it.
TEST_F(LexerFixture, NegatedClassMixedInCharset) {
    auto expected =
        R"regexp(s0:}['0'-'9'],['A'-'Z'],'_',['b'-'z']{->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "[a\\W]" }));
    ASSERT_EQ(expected, generateDebugStr({ "[\\Wa]" }));
}

// '0'-'3' are not in \D: [0-3\D] adds them.
TEST_F(LexerFixture, NegatedClassMixedWithRangeInCharset) {
    auto expected =
        R"regexp(s0:}['4'-'9']{->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "[0-3\\D]" }));
    ASSERT_EQ(generateDebugStr({ "\\D" }), generateDebugStr({ "[\\s\\D]" }));
}

// [^\Wa] is \w without 'a'; 'a' is already in \S, so [^\Sa] is \s.
TEST_F(LexerFixture, NegatedClassMixedInNegatedCharset) {
    auto expected =
        R"regexp(s0:{['0'-'9'],['A'-'Z'],'_',['b'-'z']}->accept 1;
)regexp";
    ASSERT_EQ(expected, generateDebugStr({ "[^\\Wa]" }));
    ASSERT_EQ(generateDebugStr({ "\\s" }), generateDebugStr({ "[^\\Sa]" }));
}
