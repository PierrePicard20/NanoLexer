// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#pragma once

#include <optional>
#include <set>
#include <vector>
#include <map>
#include <string>
#include <memory_resource>
#include <initializer_list>
#include <new>
#include <utility>

namespace RegularExpression
{
    class Interval;
    class PositionSet;
    class CharValueNode;
}

//#define TRACE_EXPREG

namespace std
{
    template <>
    class less<::RegularExpression::Interval>
    {
    public:
        bool operator()(const ::RegularExpression::Interval &lhs, const ::RegularExpression::Interval &rhs) const;
    };

    template <>
    class hash<::RegularExpression::PositionSet>
    {
        static std::hash<::RegularExpression::CharValueNode*>    hasher;
    public:
        std::size_t operator()(const ::RegularExpression::PositionSet& s) const;
    };

    template <>
    class less<::RegularExpression::CharValueNode*>
    {
    public:
        bool operator()(const ::RegularExpression::CharValueNode* lhs, const ::RegularExpression::CharValueNode* rhs) const;
    };
}

namespace RegularExpression
{
    // A character is a Unicode code point: the characters are 0 .. MAX_CHAR.
    using CHARSET_TYPE=char32_t;
    constexpr CHARSET_TYPE MAX_CHAR = 0x10FFFF;

    // The C++ expression of a character, compared with an int in the generated code: a character literal for a printable
    // ASCII character or a usual escape, else a decimal number.
    std::string char2stringExpr(CHARSET_TYPE v);

    // Memory of the syntax tree nodes and character sets of one LexerGenerator (docs/adr/0001-syntax-tree-in-monotonic-arena.md).
    // They are referenced by raw pointers and never destroyed one by one: releasing the arena's buffer is the whole
    // cleanup. So every member of a node or a set that allocates must allocate from resource().
    class Arena
    {
        std::pmr::monotonic_buffer_resource m_resource;

    public:
        Arena() = default;
        Arena(const Arena&) = delete;
        Arena& operator=(const Arena&) = delete;

        template <typename T, typename... Args>
        T* make(Args&&... args)
        {
            return ::new (m_resource.allocate(sizeof(T), alignof(T))) T(std::forward<Args>(args)...);
        }

        inline std::pmr::memory_resource* resource() { return &m_resource; }
    };

    class CharValueNode;
    class ExpressionNode;
    class Set;

    // A set of positions, ordered by node id. In a node, it allocates from the node's arena; a copy allocates from the
    // default resource (the copy constructor of a std::pmr container does not propagate its memory resource), which is
    // what the DFA states built from these sets use.
    class PositionSet : public std::pmr::set<CharValueNode*>
    {
    public:
        PositionSet() {}
        explicit PositionSet(std::pmr::memory_resource* resource) :std::pmr::set<CharValueNode*>(resource) {}
        PositionSet(const PositionSet &s) :std::pmr::set<CharValueNode*>(s) {}
        PositionSet(PositionSet &&s) noexcept :std::pmr::set<CharValueNode*>(std::move(s)) {}
        PositionSet(CharValueNode *v) { insert(v); }

        int getAcceptLexId() const;
        bool operator ==(const PositionSet& s) const;
        PositionSet& operator=(PositionSet&& set);

        std::string toDebugIdList() const;
    };


    class Interval;
	class MultiInterval;

    // A character set. The operations create their result in 'arena', or return one of their operands or one of the
    // static sets (EmptySet, WholeSet): a result is never modified, and an operand is never modified either.
    //
    // Invariants of every result of intersectWith, unionWith, substract and reverse (never null):
    // - an empty result is the EmptySet, a result holding every code point (0 .. MAX_CHAR) is the WholeSet;
    // - the intervals of a MultiInterval, and the excluded intervals of a MultiAntiInterval, are sorted, disjoint and
    //   not adjacent (addInterval merges them), and there is at least one.
    // The operations do not rely on these invariants for their operands: a MultiInterval built empty, or a
    // MultiAntiInterval excluding nothing or everything, is a valid operand.
    // operator== compares the characters held, not the representation: an Interval [a-b], a single-interval
    // MultiInterval and a MultiAntiInterval holding the same characters are equal.
    class Set
    {
    public:
        enum class Operation { Intersection, Union, Difference };
        // the binary operations of every class: computed on the normalized lists of intervals of their members
        static const Set* combine(const Set* a, const Set* b, Operation operation, Arena& arena);
        static bool sameMembers(const Set& a, const Set& b);

        virtual const Set* intersectWith(const Set* i, Arena& arena) const = 0;
        virtual const Set* unionWith(const Set* i, Arena& arena) const = 0;
        virtual const Set* substract(const Set* i, Arena& arena) const = 0;
        virtual const Set* reverse(Arena& arena) const = 0;
        virtual bool operator ==(const Set& s) const = 0;
        virtual const Set* clone(Arena& arena) const = 0;
        virtual std::string toCpp(const std::string& varName, bool inverse) const = 0;
        virtual std::string toDebugString() const = 0;

        static const Interval* convertToInterval(const Set* s, Arena& arena);

        // the predefined classes: immutable, outside any arena, shared by all generators
		static const MultiInterval* getWordSet();			//				\w: word; \W: all but a word
		static const MultiInterval* getAlphabeticSet();	// [:alpha:]
		static const MultiInterval* getAlphanumericSet();	// [:alnum:]
		static const MultiInterval* getLowerSet();		// [:lower:]
		static const MultiInterval* getUpperSet();		// [:upper:]
		static const MultiInterval* getDigitSet();		// [:digit:] or \d: a digit;\D: non-digit
		static const MultiInterval* getHexaDigitSet();	// [:xdigit:]
		static const MultiInterval* getSpaceSet();		// [:space:] or \s: spaces; \S: all but spaces
		static const MultiInterval* getBlankSet();		// [:blank:]
		static const MultiInterval* getControlSet();		// [:cntrl:]
		static const MultiInterval* getPrintSet();		// [:print:]
		static const MultiInterval* getGraphSet();		// [:graph:]
		static const MultiInterval* getPunctSet();		// [:punct:]
	};


    class EmptySet : public Set
    {
        EmptySet();
    public:
        static const EmptySet* get();
        virtual const Set* intersectWith(const Set* i, Arena& arena) const override;
        virtual const Set* unionWith(const Set* i, Arena& arena) const override;
        virtual const Set* substract(const Set* i, Arena& arena) const override;
        virtual const Set* reverse(Arena& arena) const override;
        virtual bool operator ==(const Set& s) const override;
        virtual const Set* clone(Arena& arena) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
    };

    class WholeSet : public Set
    {
        WholeSet();
    public:
        static const WholeSet* get();
        virtual const Set* intersectWith(const Set* i, Arena& arena) const override;
        virtual const Set* unionWith(const Set* i, Arena& arena) const override;
        virtual const Set* substract(const Set* i, Arena& arena) const override;
        virtual const Set* reverse(Arena& arena) const override;
        virtual bool operator ==(const Set& s) const override;
        virtual const Set* clone(Arena& arena) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
    };

    class Interval : public Set
    {
        CHARSET_TYPE m_min, m_max;

    public:
        Interval(CHARSET_TYPE min, CHARSET_TYPE max);

        inline CHARSET_TYPE getMin() const { return m_min; }
        inline CHARSET_TYPE getMax() const { return m_max; }
        bool intersects(const Interval &i) const;
        // sets 'merged' and returns true if the union of the two intervals is a single interval
        bool mergeWith(const Interval &i, Interval& merged) const;
        const Set* intersectWith(const Interval &i, Arena& arena) const;    // EmptySet if disjoint, never null
        const Set* unionWith(const Interval &i, Arena& arena) const;
        const Set* substract(const Interval &i, Arena& arena) const;

        virtual const Set* intersectWith(const Set* i, Arena& arena) const override;
        virtual const Set* unionWith(const Set* i, Arena& arena) const override;
        virtual const Set* substract(const Set* i, Arena& arena) const override;
        virtual const Set* reverse(Arena& arena) const override;
        virtual bool operator ==(const Set& s) const override;
        // exact match for two intervals: without it, C++20 finds 'a == b' and its reversed form 'b == a' equally good
        inline bool operator ==(const Interval& i) const { return operator==(static_cast<const Set&>(i)); }
        virtual const Set* clone(Arena& arena) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
    };

    class MultiInterval : public Set
    {
        std::pmr::set<Interval>   m_intervals;

    public:
        explicit MultiInterval(Arena& arena);
        MultiInterval(const MultiInterval &m, Arena& arena);
        // allocates from the default resource: for the predefined sets only
        MultiInterval(std::initializer_list<Interval> intervals);
        MultiInterval(const MultiInterval &m) = delete;
        inline const std::pmr::set<Interval>& getIntervals() const { return m_intervals; }
        void addInterval(const Interval &i);
		void addInterval(const std::pmr::set<Interval>& i);
        const Set* intersectWith(const Interval &i, Arena& arena) const;    // EmptySet if empty, never null
        const Set* unionWith(const Interval &i, Arena& arena) const;

        virtual const Set* intersectWith(const Set* i, Arena& arena) const override;
        virtual const Set* unionWith(const Set* i, Arena& arena) const override;
        virtual const Set* substract(const Set* i, Arena& arena) const override;
        virtual const Set* reverse(Arena& arena) const override;
        virtual bool operator ==(const Set& s) const override;
        virtual const Set* clone(Arena& arena) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
    };

    class MultiAntiInterval : public Set
    {
        std::pmr::set<Interval>   m_intervals;

    public:
        explicit MultiAntiInterval(Arena& arena);
        MultiAntiInterval(const MultiAntiInterval &m, Arena& arena);
        MultiAntiInterval(const MultiAntiInterval &m) = delete;
        inline const std::pmr::set<Interval>& getIntervals() const { return m_intervals; }
        void addInterval(const Interval &i);
        // the same characters as explicit intervals: the whole alphabet minus the excluded intervals
        MultiInterval* toMultiInterval(Arena& arena) const;
        // the same results as the virtual operations: any canonical set, never null
        const Set* intersectWith(const Interval &i, Arena& arena) const;
        const Set* unionWith(const Interval &i, Arena& arena) const;

        virtual const Set* intersectWith(const Set* i, Arena& arena) const override;
        virtual const Set* unionWith(const Set* i, Arena& arena) const override;
        virtual const Set* substract(const Set* i, Arena& arena) const override;
        virtual const Set* reverse(Arena& arena) const override;
        virtual bool operator ==(const Set& s) const override;
        virtual const Set* clone(Arena& arena) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
    };

    ///////////////////////////////////////////////////////////////////////////////////////////////////
    // Syntax tree nodes. Each one is created in an Arena, with its members, and references other nodes and sets of the
    // same arena (or the static sets) by raw pointers.

    class BaseLexerTreeNode
    {
    protected:
        PositionSet	    m_FirstPos;
        PositionSet	    m_LastPos;
        PositionSet	    m_NextPos;

        explicit BaseLexerTreeNode(Arena& arena);

    public:
        BaseLexerTreeNode(const BaseLexerTreeNode&) = delete;
        BaseLexerTreeNode& operator=(const BaseLexerTreeNode&) = delete;

        inline const PositionSet& getFirstPos() const { return m_FirstPos; }
        inline const PositionSet& getLastPos() const { return m_LastPos; }
        inline const PositionSet& getNextPos() const { return m_NextPos; }

        inline void addFirst(CharValueNode* node) { m_FirstPos.insert(node); }
        inline void addFirst(const PositionSet& nodes) { m_FirstPos.insert(nodes.begin(), nodes.end()); }
        inline void addLast(CharValueNode* node) { m_LastPos.insert(node); }
        inline void addLast(const PositionSet& nodes) { m_LastPos.insert(nodes.begin(), nodes.end()); }
        inline void addNext(const PositionSet& nodes) { m_NextPos.insert(nodes.begin(), nodes.end()); }

        virtual void computeNextPos() = 0;
        virtual void computeFirstPos() = 0;
        virtual void computeLastPos() = 0;

        virtual bool nullable() = 0;
        // The length in characters of every text matched, or nothing when the texts matched may have different lengths.
        virtual std::optional<int> fixedLength() const = 0;
        virtual BaseLexerTreeNode* clone(Arena& arena) const = 0;
        virtual std::string toDebugString() const = 0;
        virtual int getAcceptLexId() const = 0;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) = 0;
#endif
    };

    class ConcatNode : public BaseLexerTreeNode
    {
        std::pmr::vector<BaseLexerTreeNode*>	m_Children;

    public:
        explicit ConcatNode(Arena& arena);
        ConcatNode(Arena& arena, const std::vector<BaseLexerTreeNode*>& children);

        void addChild(BaseLexerTreeNode*	child);
        inline const std::pmr::vector<BaseLexerTreeNode*>& getChildren() const { return m_Children; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class OrNode : public BaseLexerTreeNode
    {
        std::pmr::vector<BaseLexerTreeNode*>	m_Children;

    public:
        explicit OrNode(Arena& arena);
        OrNode(Arena& arena, const std::vector<BaseLexerTreeNode*>& children);

        void addChild(BaseLexerTreeNode*	child);
        inline const std::pmr::vector<BaseLexerTreeNode*>& getChildren() const { return m_Children; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class OptionNode : public BaseLexerTreeNode
    {
        BaseLexerTreeNode*	m_pChild;

    public:
        OptionNode(Arena& arena, BaseLexerTreeNode*	child);

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class PlusNode : public BaseLexerTreeNode
    {
        BaseLexerTreeNode*	m_pChild;

    public:
        PlusNode(Arena& arena, BaseLexerTreeNode*	child);

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class StarNode : public BaseLexerTreeNode
    {
        BaseLexerTreeNode*	m_pChild;

    public:
        StarNode(Arena& arena, BaseLexerTreeNode*	child);

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class CharValueNode : public BaseLexerTreeNode
    {
        int id;
        static int nextId;
    public:
        explicit CharValueNode(Arena& arena);
        virtual const Set* getValuesSet() = 0;
        virtual bool operator==(const CharValueNode& node) const = 0;
        virtual std::string toCpp(const std::string& varName, bool inverse) const = 0;
        virtual std::optional<int> fixedLength() const override;    // 1: one character of the set
        virtual int getAcceptLexId() const override;
        int getId() const;
    };

    class LeafNode : public CharValueNode
    {
        const Set*		m_Val;
        std::optional<CHARSET_TYPE> m_written;
    public:
		// 'written': the character of the expression this node stands for, if it is one. A case-insensitive character
		// has several values.
		LeafNode(Arena& arena, const Set* i, std::optional<CHARSET_TYPE> written = std::nullopt);
        // Stands for an expression that could not be parsed, whose error is reported: it matches nothing.
        static LeafNode* makeInvalid(Arena& arena);

        inline const Set* getVal() const { return m_Val; }
        inline std::optional<CHARSET_TYPE> getWritten() const { return m_written; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual const Set* getValuesSet() override;

        virtual bool nullable() override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual bool operator==(const CharValueNode& node) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    // The line end required by a rule r$: a '\n', given back as any trailing context. The end of the input is a line end
    // too, but not a character, so it is in no set: LexerContext::ComputeLexer() recognizes the states where the line end
    // is expected by this position.
    class LineEndNode : public LeafNode
    {
    public:
        explicit LineEndNode(Arena& arena);

        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
    };

    class RangeNode : public CharValueNode
    {
        MultiInterval*    m_Val;
    public:
        explicit RangeNode(Arena& arena);
        void addInterval(const Interval& i);

        inline const MultiInterval* getVal() const { return m_Val; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual const Set* getValuesSet() override;

        virtual bool nullable() override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual bool operator==(const CharValueNode& node) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class ExceptNode : public CharValueNode
    {
        MultiAntiInterval*   m_Val;

    public:
        explicit ExceptNode(Arena& arena);

        void addException(const Interval&	exception);

        inline const MultiAntiInterval* getVal() const { return m_Val; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual const Set* getValuesSet() override;

        virtual bool nullable() override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual bool operator==(const CharValueNode& node) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class EndNode : public CharValueNode
    {
        short		m_idLexAccepted;

    public:
        EndNode(Arena& arena, short idLexAccepted);

        inline short getIdLexAccepted() const { return m_idLexAccepted; }

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual const Set* getValuesSet() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual bool operator==(const CharValueNode& node) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;
        virtual int getAcceptLexId() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };

    class EmptyNode : public CharValueNode
    {
    public:
        explicit EmptyNode(Arena& arena);

        virtual void computeNextPos() override;
        virtual void computeFirstPos() override;
        virtual void computeLastPos() override;

        virtual const Set* getValuesSet() override;

        virtual bool nullable() override;
        virtual std::optional<int> fixedLength() const override;
        virtual BaseLexerTreeNode* clone(Arena& arena) const override;
        virtual bool operator==(const CharValueNode& node) const override;
        virtual std::string toCpp(const std::string& varName, bool inverse) const override;
        virtual std::string toDebugString() const override;

#ifdef TRACE_EXPREG
        virtual void trace(std::ostream&     str, int indent) override;
#endif
    };
}
