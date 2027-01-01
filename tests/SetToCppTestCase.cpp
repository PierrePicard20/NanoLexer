// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../NanoLexer/LexerTreeNode.h"

#include <gtest\gtest.h>

#include <cctype>
#include <stdexcept>
#include <string>
#include <vector>

using RegularExpression::Arena;
using RegularExpression::EmptySet;
using RegularExpression::Interval;
using RegularExpression::MultiAntiInterval;
using RegularExpression::MultiInterval;
using RegularExpression::Set;

namespace
{
    // Evaluates, for a value of 'c', a condition in the grammar the sets emit:
    //   or    := and ('||' and)*
    //   and   := unary ('&&' unary)*
    //   unary := '!' unary | '(' or ')' | 'c' op value
    //   op    := '==' | '!=' | '>=' | '<=' | '<' | '>'
    //   value := decimal number | character literal ('x' or '\x')
    class ConditionEvaluator
    {
        const std::string& m_text;
        size_t m_pos = 0;
        int m_c;

        bool accept(const char* token)
        {
            auto len = std::char_traits<char>::length(token);
            if (m_text.compare(m_pos, len, token) == 0)
            {
                m_pos += len;
                return true;
            }
            return false;
        }

        void expect(const char* token)
        {
            if (!accept(token))
                throw std::runtime_error(std::string("expected '") + token + "' at " + std::to_string(m_pos) + " in " + m_text);
        }

        int value()
        {
            if (accept("'"))
            {
                int v;
                if (accept("\\"))
                {
                    char e = m_text.at(m_pos++);
                    switch (e)
                    {
                    case 'n': v = '\n'; break;
                    case 't': v = '\t'; break;
                    case 'v': v = '\v'; break;
                    case 'b': v = '\b'; break;
                    case 'r': v = '\r'; break;
                    case 'f': v = '\f'; break;
                    case 'a': v = '\a'; break;
                    case '\'': v = '\''; break;
                    case '\\': v = '\\'; break;
                    default: throw std::runtime_error("unknown escape in " + m_text);
                    }
                }
                else
                    v = (unsigned char)m_text.at(m_pos++);
                expect("'");
                return v;
            }
            size_t start = m_pos;
            while (m_pos < m_text.size() && std::isdigit((unsigned char)m_text[m_pos]))
                m_pos++;
            if (start == m_pos)
                throw std::runtime_error("expected a value at " + std::to_string(m_pos) + " in " + m_text);
            return std::stoi(m_text.substr(start, m_pos - start));
        }

        bool comparison()
        {
            expect("c");
            if (accept("=="))   return m_c == value();
            if (accept("!="))   return m_c != value();
            if (accept(">="))   return m_c >= value();
            if (accept("<="))   return m_c <= value();
            if (accept("<"))    return m_c < value();
            if (accept(">"))    return m_c > value();
            throw std::runtime_error("expected an operator at " + std::to_string(m_pos) + " in " + m_text);
        }

        bool unary()
        {
            if (accept("!"))
                return !unary();
            if (accept("("))
            {
                bool v = orExpr();
                expect(")");
                return v;
            }
            return comparison();
        }

        bool andExpr()
        {
            bool v = unary();
            while (accept("&&"))
                v = unary() && v;
            return v;
        }

        bool orExpr()
        {
            bool v = andExpr();
            while (accept("||"))
                v = andExpr() || v;
            return v;
        }

    public:
        ConditionEvaluator(const std::string& text, int c) :m_text(text), m_c(c) {}

        bool evaluate()
        {
            bool v = orExpr();
            if (m_pos != m_text.size())
                throw std::runtime_error("unexpected text at " + std::to_string(m_pos) + " in " + m_text);
            return v;
        }
    };

    bool evaluate(const std::string& condition, int c)
    {
        return ConditionEvaluator(condition, c).evaluate();
    }

    bool contains(const Set* set, int c, Arena& arena)
    {
        Interval single((RegularExpression::CHARSET_TYPE)c, (RegularExpression::CHARSET_TYPE)c);
        auto inter = set->intersectWith(&single, arena);
        return inter != EmptySet::get();   // never null
    }

    // For each c in 0-255: the condition is true exactly for the members of the set, its inverse exactly for the others.
    void checkComplement(const Set* set, Arena& arena)
    {
        auto condition = set->toCpp("c", false);
        auto inverse = set->toCpp("c", true);
        for (int c = 0; c <= 255; c++)
        {
            bool member = contains(set, c, arena);
            ASSERT_EQ(evaluate(condition, c), member) << condition << " for c=" << c;
            ASSERT_EQ(evaluate(inverse, c), !member) << inverse << " for c=" << c;
        }
    }

    const MultiInterval* makeMulti(Arena& arena, std::initializer_list<Interval> intervals)
    {
        auto set = arena.make<MultiInterval>(arena);
        for (const auto& i : intervals)
            set->addInterval(i);
        return set;
    }

    const MultiAntiInterval* makeAnti(Arena& arena, std::initializer_list<Interval> intervals)
    {
        auto set = arena.make<MultiAntiInterval>(arena);
        for (const auto& i : intervals)
            set->addInterval(i);
        return set;
    }
}

// Exact strings

TEST(SetToCppTests, IntervalSingleChar) {
    Interval i('a', 'a');
    ASSERT_EQ(i.toCpp("c", false), "c=='a'");
    ASSERT_EQ(i.toCpp("c", true), "c!='a'");
}

TEST(SetToCppTests, IntervalRange) {
    Interval i('a', 'z');
    ASSERT_EQ(i.toCpp("c", false), "c>='a'&&c<='z'");
    ASSERT_EQ(i.toCpp("c", true), "c<'a'||c>'z'");
}

TEST(SetToCppTests, MultiIntervalOneInterval) {
    Arena arena;
    auto set = makeMulti(arena, { Interval('a', 'z') });
    ASSERT_EQ(set->toCpp("c", false), "(c>='a'&&c<='z')");
    ASSERT_EQ(set->toCpp("c", true), "!((c>='a'&&c<='z'))");
}

TEST(SetToCppTests, MultiIntervalSeveralIntervals) {
    Arena arena;
    auto set = makeMulti(arena, { Interval('a', 'z'), Interval('_', '_') });
    ASSERT_EQ(set->toCpp("c", false), "(c=='_')||(c>='a'&&c<='z')");
    ASSERT_EQ(set->toCpp("c", true), "!((c=='_')||(c>='a'&&c<='z'))");
}

TEST(SetToCppTests, MultiAntiIntervalOneInterval) {
    Arena arena;
    auto set = makeAnti(arena, { Interval('a', 'z') });
    ASSERT_EQ(set->toCpp("c", false), "!((c>='a'&&c<='z'))");
    ASSERT_EQ(set->toCpp("c", true), "(c>='a'&&c<='z')");
}

TEST(SetToCppTests, MultiAntiIntervalSeveralIntervals) {
    Arena arena;
    auto set = makeAnti(arena, { Interval('a', 'z'), Interval('_', '_') });
    ASSERT_EQ(set->toCpp("c", false), "!((c=='_')||(c>='a'&&c<='z'))");
    ASSERT_EQ(set->toCpp("c", true), "(c=='_')||(c>='a'&&c<='z')");
}

// Complement property, by evaluating the conditions

TEST(SetToCppTests, IntervalComplement) {
    Arena arena;
    std::vector<Interval> intervals = {
        Interval('a', 'a'), Interval('a', 'z'), Interval(0, 0), Interval(255, 255),
        Interval(0, 'x'), Interval('x', 255), Interval(0, 255), Interval('\n', '\n'),
        Interval('\'', '\\'), Interval(128, 200),
    };
    for (const auto& i : intervals)
        checkComplement(&i, arena);
}

TEST(SetToCppTests, MultiIntervalComplement) {
    Arena arena;
    checkComplement(makeMulti(arena, { Interval('a', 'z') }), arena);
    checkComplement(makeMulti(arena, { Interval('a', 'z'), Interval('_', '_') }), arena);
    checkComplement(makeMulti(arena, { Interval(0, '\t'), Interval('0', '9'), Interval(200, 255) }), arena);
    checkComplement(makeMulti(arena, { Interval('\'', '\''), Interval('\\', '\\') }), arena);
}

TEST(SetToCppTests, MultiAntiIntervalComplement) {
    Arena arena;
    checkComplement(makeAnti(arena, { Interval('a', 'z') }), arena);
    checkComplement(makeAnti(arena, { Interval('a', 'z'), Interval('_', '_') }), arena);
    checkComplement(makeAnti(arena, { Interval(0, '\t'), Interval('0', '9'), Interval(200, 255) }), arena);
    checkComplement(makeAnti(arena, { Interval('\n', '\n') }), arena);
}
