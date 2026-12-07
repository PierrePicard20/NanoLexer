#include "LexerTreeNode.h"

#include <cassert>
#include <string>

namespace std
{
    bool less<::RegularExpression::Interval>::operator()(const ::RegularExpression::Interval &lhs, const ::RegularExpression::Interval &rhs) const
    {
        if (lhs.getMin() == rhs.getMin())
            return lhs.getMax() < rhs.getMax();
        else
            return lhs.getMin() < rhs.getMin();
    }

    std::hash<::RegularExpression::CharValueNode*>    hash<::RegularExpression::PositionSet>::hasher;

    std::size_t hash<::RegularExpression::PositionSet>::operator()(const ::RegularExpression::PositionSet& s) const
    {
        size_t hash_val = 1;
        for (auto pos : s)
        {
            hash_val += hasher(pos);
            hash_val *= 17;
        };
        return hash_val;
    }

    bool less<::RegularExpression::CharValueNode*>::operator()(const::RegularExpression::CharValueNode * lhs, const::RegularExpression::CharValueNode * rhs) const
    {
        return lhs->getId() < rhs->getId();
    }
}

namespace RegularExpression
{
    std::string char2stringExpr(unsigned char v)
    {
        switch (v)
        {
        case '\n': return "'\\n'";
        case '\t': return "'\\t'";
        case '\v': return "'\\v'";
        case '\b': return "'\\b'";
        case '\r': return "'\\r'";
        case '\f': return "'\\f'";
        case '\a': return "'\\a'";
        case '\'': return "'\\''";
        case '\\': return "'\\\\'";
        default:
            std::string str;
            if (v >= 32 && v <= 126)
            {
                // printable characters
                str = "'";
                str += v;
                str += "'";
            }
            else
            {
                str = std::to_string(v);
            }
            return str;
        }
    }

    ///////////////////////////////////////////////////////////////
    //	class BaseLexerTreeNode

    BaseLexerTreeNode::BaseLexerTreeNode(Arena& arena)
        :m_FirstPos(arena.resource()), m_LastPos(arena.resource()), m_NextPos(arena.resource())
    {
    }

    ///////////////////////////////////////////////////////////////
    //	class ConcatNode

    ConcatNode::ConcatNode(Arena& arena)
        :BaseLexerTreeNode(arena), m_Children(arena.resource())
    {
    }

    ConcatNode::ConcatNode(Arena& arena, const std::vector<BaseLexerTreeNode*>& children)
        :BaseLexerTreeNode(arena), m_Children(children.begin(), children.end(), arena.resource())
    {
        assert(m_Children[0]);
    }

    void ConcatNode::addChild(BaseLexerTreeNode*	child)
    {
        m_Children.push_back(child);
    }

    bool ConcatNode::nullable()
    {
        for (const auto &child : m_Children)
        {
            if (!child->nullable())
                return false;
        }
        return true;
    }

    BaseLexerTreeNode* ConcatNode::clone(Arena& arena) const
    {
        auto concat = arena.make<ConcatNode>(arena);
        for (auto child : m_Children)
        {
            concat->m_Children.push_back(child->clone(arena));
            assert(m_Children.back());
        }
        return concat;
    }

    std::string ConcatNode::toDebugString() const
    {
        std::string debug = "(";
        for (auto child : m_Children)
        {
            if (debug.size() > 1)
                debug += ".";
            debug += child->toDebugString();
        }
        debug += ")";
        return debug;
    }

    int ConcatNode::getAcceptLexId() const
    {
        auto minLex = -1;
        for (auto child : m_Children)
        {
            auto lex = child->getAcceptLexId();
            if (minLex == -1 || lex < minLex)
                minLex = lex;
        }
        return minLex;
    }

    void ConcatNode::computeNextPos()
    {
        std::vector<BaseLexerTreeNode*> arrayPrevious;
        for (auto *child : m_Children)
        {
            for (auto *previous : arrayPrevious)
            {
                for (auto &last : previous->getLastPos())
                {
                    last->addNext(child->getFirstPos());
                }
            }
            if (!child->nullable())
                arrayPrevious.clear();
            arrayPrevious.push_back(child);
            child->computeNextPos();
        }
    }

    void ConcatNode::computeFirstPos()
    {
        auto nullable = true;
        for (auto *child : m_Children)
        {
            child->computeFirstPos();
            if (nullable)
                addFirst(child->getFirstPos());
            if (!child->nullable())
                nullable = false;
        }
    }

    void ConcatNode::computeLastPos()
    {
        auto nullable = true;
        for (auto iter = m_Children.rbegin()
            ; iter != m_Children.rend()
            ; iter++)
        {
            auto *child = *iter;
            child->computeLastPos();
            if (nullable)
                addLast(child->getLastPos());
            if (!child->nullable())
                nullable = false;
        }
    }

#ifdef TRACE_EXPREG
    void ConcatNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "node CONCAT" << "    First(" << m_FirstPos.toDebugIdList() << ")    Next(" << m_NextPos.toDebugIdList() << ")    Last(" << m_LastPos.toDebugIdList() << ")" << std::endl;
        for (auto child : m_Children)
        {
            child->trace(str, indent + 1);
        }
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class OrNode

    OrNode::OrNode(Arena& arena)
        :BaseLexerTreeNode(arena), m_Children(arena.resource())
    {
    }

    OrNode::OrNode(Arena& arena, const std::vector<BaseLexerTreeNode*>& children)
        :BaseLexerTreeNode(arena), m_Children(children.begin(), children.end(), arena.resource())
    {
    }

    void OrNode::addChild(BaseLexerTreeNode*	child)
    {
        m_Children.push_back(child);
    }

    bool OrNode::nullable()
    {
        for (const auto &child : m_Children)
        {
            if (child->nullable())
                return true;
        }
        return false;
    }

    BaseLexerTreeNode* OrNode::clone(Arena& arena) const
    {
        auto node = arena.make<OrNode>(arena);
        for (auto child : m_Children)
        {
            node->m_Children.push_back(child->clone(arena));
        }
        return node;
    }

    std::string OrNode::toDebugString() const
    {
        std::string debug = "(";
        for (auto child : m_Children)
        {
            if (debug.size() > 1)
                debug += "|";
            debug += child->toDebugString();
        }
        debug += ")";
        return debug;
    }

    int OrNode::getAcceptLexId() const
    {
        auto minLex = -1;
        for (auto child : m_Children)
        {
            auto lex = child->getAcceptLexId();
            if (minLex == -1 || lex < minLex)
                minLex = lex;
        }
        return minLex;
    }

    void OrNode::computeNextPos()
    {
        for (auto *child : m_Children)
        {
            child->computeNextPos();
        }
    }

    void OrNode::computeFirstPos()
    {
        for (auto *child : m_Children)
        {
            child->computeFirstPos();
            addFirst(child->getFirstPos());
        }
    }

    void OrNode::computeLastPos()
    {
        for (auto *child : m_Children)
        {
            child->computeLastPos();
            addLast(child->getLastPos());
        }
    }

#ifdef TRACE_EXPREG
    void OrNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "node OR" << "    First(" << m_FirstPos.toDebugIdList() << ")    Next(" << m_NextPos.toDebugIdList() << ")    Last(" << m_LastPos.toDebugIdList() << ")" << std::endl;
        for (auto child : m_Children)
        {
            child->trace(str, indent + 1);
        }
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class OptionNode

    OptionNode::OptionNode(Arena& arena, BaseLexerTreeNode*	child)
        :BaseLexerTreeNode(arena), m_pChild(child)
    {
    }

    bool OptionNode::nullable()
    {
        return true;
    }

    BaseLexerTreeNode* OptionNode::clone(Arena& arena) const
    {
        return arena.make<OptionNode>(arena, m_pChild->clone(arena));
    }

    std::string OptionNode::toDebugString() const
    {
        std::string debug = "(";
        debug += m_pChild->toDebugString();
        debug += ")?";
        return debug;
    }

    int OptionNode::getAcceptLexId() const
    {
        // cannot contain end node
        return -1;
    }

    void OptionNode::computeNextPos()
    {
        m_pChild->computeNextPos();
        addNext(m_pChild->getNextPos());
    }

    void OptionNode::computeFirstPos()
    {
        m_pChild->computeFirstPos();
        addFirst(m_pChild->getFirstPos());
    }

    void OptionNode::computeLastPos()
    {
        m_pChild->computeLastPos();
        addLast(m_pChild->getLastPos());
    }

#ifdef TRACE_EXPREG
    void OptionNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "node OPTION" << "    First(" << m_FirstPos.toDebugIdList() << ")    Next(" << m_NextPos.toDebugIdList() << ")    Last(" << m_LastPos.toDebugIdList() << ")" << std::endl;
        m_pChild->trace(str, indent + 1);
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class PlusNode

    PlusNode::PlusNode(Arena& arena, BaseLexerTreeNode*	child)
        :BaseLexerTreeNode(arena), m_pChild(child)
    {
    }

    bool PlusNode::nullable()
    {
        return m_pChild->nullable();
    }

    BaseLexerTreeNode* PlusNode::clone(Arena& arena) const
    {
        return arena.make<PlusNode>(arena, m_pChild->clone(arena));
    }

    std::string PlusNode::toDebugString() const
    {
        std::string debug = "(";
        debug += m_pChild->toDebugString();
        debug += ")+";
        return debug;
    }

    int PlusNode::getAcceptLexId() const
    {
        // cannot contain end node
        return -1;
    }

    void PlusNode::computeNextPos()
    {
        for (auto last : m_LastPos)
        {
            last->addNext(m_FirstPos);
        }
        m_pChild->computeNextPos();
    }

    void PlusNode::computeFirstPos()
    {
        m_pChild->computeFirstPos();
        addFirst(m_pChild->getFirstPos());
    }

    void PlusNode::computeLastPos()
    {
        m_pChild->computeLastPos();
        addLast(m_pChild->getLastPos());
    }

#ifdef TRACE_EXPREG
    void PlusNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "node PLUS" << "    First(" << m_FirstPos.toDebugIdList() << ")    Next(" << m_NextPos.toDebugIdList() << ")    Last(" << m_LastPos.toDebugIdList() << ")" << std::endl;
        m_pChild->trace(str, indent + 1);
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class StarNode

    StarNode::StarNode(Arena& arena, BaseLexerTreeNode*	child)
        :BaseLexerTreeNode(arena), m_pChild(child)
    {
    }

    void StarNode::computeNextPos()
    {
        for (auto last : m_LastPos)
        {
            last->addNext(m_FirstPos);
        }
        m_pChild->computeNextPos();
    }

    void StarNode::computeFirstPos()
    {
        m_pChild->computeFirstPos();
        addFirst(m_pChild->getFirstPos());
    }

    void StarNode::computeLastPos()
    {
        m_pChild->computeLastPos();
        addLast(m_pChild->getLastPos());
    }

    bool StarNode::nullable()
    {
        return true;
    }

    BaseLexerTreeNode* StarNode::clone(Arena& arena) const
    {
        return arena.make<StarNode>(arena, m_pChild);
    }

    std::string StarNode::toDebugString() const
    {
        std::string debug = "(";
        debug += m_pChild->toDebugString();
        debug += ")*";
        return debug;
    }

    int StarNode::getAcceptLexId() const
    {
        // cannot contain end node
        return -1;
    }

#ifdef TRACE_EXPREG
    void StarNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "node STAR" << "    First(" << m_FirstPos.toDebugIdList() << ")    Next(" << m_NextPos.toDebugIdList() << ")    Last(" << m_LastPos.toDebugIdList() << ")" << std::endl;
        m_pChild->trace(str, indent + 1);
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class LeafNode

	LeafNode::LeafNode(Arena& arena, const Set* i)
        :CharValueNode(arena), m_Val(i)
	{
	}

    bool LeafNode::nullable()
    {
        return false;
    }

    BaseLexerTreeNode* LeafNode::clone(Arena& arena) const
    {
        return arena.make<LeafNode>(arena, m_Val->clone(arena));
    }

    bool LeafNode::operator==(const CharValueNode & node) const
    {
        auto leaf = dynamic_cast<const LeafNode*>(&node);
        if (leaf)
        {
            return m_Val == leaf->m_Val;
        }
        return false;
    }

    std::string LeafNode::toCpp(const std::string& varName, bool inverse) const
    {
        return m_Val->toCpp(varName, inverse);
    }

    std::string LeafNode::toDebugString() const
    {
        return m_Val->toDebugString();
    }

    void LeafNode::computeNextPos()
    {
        // nothing to do
    }

    void LeafNode::computeFirstPos()
    {
        addFirst(this);
    }

    void LeafNode::computeLastPos()
    {
        addLast(this);
    }

    const Set* LeafNode::getValuesSet()
    {
        return m_Val;
    }

#ifdef TRACE_EXPREG
    void LeafNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "#" << getId() << " value ";
        str << m_Val->toDebugString() << "    Next(" << m_NextPos.toDebugIdList() << ")";
        str << std::endl;
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class RangeNode
    RangeNode::RangeNode(Arena& arena)
        :CharValueNode(arena), m_Val(arena.make<MultiInterval>(arena))
    {
    }

    void RangeNode::addInterval(const Interval& i)
    {
        m_Val->addInterval(i);
    }

    void RangeNode::computeNextPos()
    {
        // nothing to do
    }

    void RangeNode::computeFirstPos()
    {
        addFirst(this);
    }

    void RangeNode::computeLastPos()
    {
        addLast(this);
    }

    const Set* RangeNode::getValuesSet()
    {
        return m_Val;
    }

    bool RangeNode::nullable()
    {
        return false;
    }

    BaseLexerTreeNode* RangeNode::clone(Arena& arena) const
    {
        auto p = arena.make<RangeNode>(arena);
        for (const auto& inter : m_Val->getIntervals())
        {
            p->addInterval(inter);
        }
        return p;
    }

    bool RangeNode::operator==(const CharValueNode & node) const
    {
        auto range = dynamic_cast<const RangeNode*>(&node);
        if (range)
        {
            return m_Val == range->m_Val;
        }
        return false;
    }

    std::string RangeNode::toCpp(const std::string & varName, bool inverse) const
    {
        return m_Val->toCpp(varName, inverse);
    }

    std::string RangeNode::toDebugString() const
    {
        return m_Val->toDebugString();
    }

#ifdef TRACE_EXPREG
    void RangeNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "#" << getId() << " value ";
        str << m_Val->toDebugString() << "    Next(" << m_NextPos.toDebugIdList() << ")";
        str << std::endl;
    }
#endif


    ///////////////////////////////////////////////////////////////
    //	class ExceptNode

    ExceptNode::ExceptNode(Arena& arena)
        :CharValueNode(arena), m_Val(arena.make<MultiAntiInterval>(arena))
    {
    }

    void ExceptNode::addException(const Interval&	exception)
    {
        m_Val->addInterval(exception);
    }

    void ExceptNode::computeNextPos()
    {
        // nothing to do
    }

    void ExceptNode::computeFirstPos()
    {
        addFirst(this);
    }

    void ExceptNode::computeLastPos()
    {
        addLast(this);
    }

    const Set* ExceptNode::getValuesSet()
    {
        return m_Val;
    }

    bool ExceptNode::nullable()
    {
        return false;
    }

    BaseLexerTreeNode* ExceptNode::clone(Arena& arena) const
    {
        auto node = arena.make<ExceptNode>(arena);
        for (const auto& val : m_Val->getIntervals())
        {
            node->addException(val);
        }
        return node;
    }

    bool ExceptNode::operator==(const CharValueNode & node) const
    {
        auto except = dynamic_cast<const ExceptNode*>(&node);
        if (except)
        {
            return m_Val == except->m_Val;
        }
        return false;
    }

    std::string ExceptNode::toCpp(const std::string & varName, bool inverse) const
    {
        return m_Val->toCpp(varName, inverse);
    }

    std::string ExceptNode::toDebugString() const
    {
        return m_Val->toDebugString();
    }

#ifdef TRACE_EXPREG
    void ExceptNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "#" << getId() << " value ";
        str << m_Val->toDebugString() << "    Next(" << m_NextPos.toDebugIdList() << ")";
        str << std::endl;
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class EndNode

    EndNode::EndNode(Arena& arena, short idLexAccepted)
        :CharValueNode(arena)
    {
        m_idLexAccepted = idLexAccepted;
    }

    bool EndNode::nullable()
    {
        return false;
    }

    BaseLexerTreeNode* EndNode::clone(Arena& arena) const
    {
        return arena.make<EndNode>(arena, m_idLexAccepted);
    }

    bool EndNode::operator==(const CharValueNode & node) const
    {
        auto end = dynamic_cast<const EndNode*>(&node);
        if (end)
        {
            return m_idLexAccepted == end->m_idLexAccepted;
        }
        return false;
    }

    std::string EndNode::toCpp(const std::string & varName, bool inverse) const
    {
        assert(false);
        return "#error // end node";
    }

    std::string EndNode::toDebugString() const
    {
        std::string debug = "accept ";
        debug += std::to_string(m_idLexAccepted);
        return debug;
    }

    int EndNode::getAcceptLexId() const
    {
        return m_idLexAccepted;
    }

    void EndNode::computeNextPos()
    {
        // nothing to do
    }

    void EndNode::computeFirstPos()
    {
        addFirst(this);
    }

    void EndNode::computeLastPos()
    {
        addLast(this);
    }

    const Set* EndNode::getValuesSet()
    {
        return EmptySet::get();
    }

#ifdef TRACE_EXPREG
    void EndNode::trace(std::ostream&     str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "#" << getId() << " node END" << std::endl;
    }
#endif

    ///////////////////////////////////////////////////////////////
    //	class EmptyNode

    EmptyNode::EmptyNode(Arena& arena)
        :CharValueNode(arena)
    {
    }

    bool EmptyNode::nullable()
    {
        return true;
    }

    BaseLexerTreeNode* EmptyNode::clone(Arena& arena) const
    {
        return arena.make<EmptyNode>(arena);
    }

    bool EmptyNode::operator==(const CharValueNode & node) const
    {
        return dynamic_cast<const EmptyNode*>(&node)!=nullptr;
    }

    std::string EmptyNode::toCpp(const std::string & varName, bool inverse) const
    {
        assert(false);
        return "#error // empty node";
    }

    std::string EmptyNode::toDebugString() const
    {
        return "()";
    }

#ifdef TRACE_EXPREG
    void EmptyNode::trace(std::ostream & str, int indent)
    {
        for (int i = 0; i < indent; i++)
            str << "    ";
        str << "#" << getId() << " node EMPTY" << std::endl;
    }
#endif

    void EmptyNode::computeNextPos()
    {
        // nothing to do
    }

    void EmptyNode::computeFirstPos()
    {
    }

    void EmptyNode::computeLastPos()
    {
    }

    const Set* EmptyNode::getValuesSet()
    {
        return EmptySet::get();
    }

    ///////////////////////////////////////////////////////////////
    //	classes Set

	const MultiInterval* Set::getWordSet()
	{
		static const MultiInterval set{ Interval('0', '9'), Interval('a', 'z'), Interval('A', 'Z'), Interval('_', '_') };
		return &set;
	}
	const MultiInterval* Set::getAlphabeticSet()
	{
		static const MultiInterval set{ Interval('a', 'z'), Interval('A', 'Z') };
		return &set;
	}
	const MultiInterval* Set::getAlphanumericSet()
	{
		static const MultiInterval set{ Interval('0', '9'), Interval('a', 'z'), Interval('A', 'Z') };
		return &set;
	}
	const MultiInterval* Set::getLowerSet()
	{
		static const MultiInterval set{ Interval('a', 'z') };
		return &set;
	}
	const MultiInterval* Set::getUpperSet()
	{
		static const MultiInterval set{ Interval('A', 'Z') };
		return &set;
	}
	const MultiInterval* Set::getDigitSet()
	{
		static const MultiInterval set{ Interval('0', '9') };
		return &set;
	}
	const MultiInterval* Set::getHexaDigitSet()
	{
		static const MultiInterval set{ Interval('0', '9'), Interval('a', 'f'), Interval('A', 'F') };
		return &set;
	}
	const MultiInterval* Set::getSpaceSet()
	{
		static const MultiInterval set{ Interval(' ', ' '), Interval('\t', '\t'), Interval('\n', '\n'), Interval('\v', '\v'), Interval('\f', '\f'), Interval('\r', '\r') };
		return &set;
	}
	const MultiInterval* Set::getBlankSet()
	{
		static const MultiInterval set{ Interval(' ', ' '), Interval('\t', '\t') };
		return &set;
	}
	const MultiInterval* Set::getControlSet()
	{
		static const MultiInterval set{ Interval(0, 31), Interval(127, 127) };
		return &set;
	}
	const MultiInterval* Set::getPrintSet()
	{
		static const MultiInterval set{ Interval(32, 126) };
		return &set;
	}
	const MultiInterval* Set::getGraphSet()
	{
		static const MultiInterval set{ Interval(33, 126) };
		return &set;
	}
	const MultiInterval* Set::getPunctSet()
	{
		static const MultiInterval set{ Interval(33, 47), Interval(58, 64), Interval(91, 96), Interval(123, 126) };
		return &set;
	}

    const Interval* Set::convertToInterval(const Set* s, Arena& arena)
    {
        auto *interval = dynamic_cast<const Interval*>(s);
        if (interval)
            return interval;
        auto *multi = dynamic_cast<const MultiInterval*>(s);
        if (multi && multi->getIntervals().size() == 1)
        {
            const auto& i = *multi->getIntervals().begin();
            return arena.make<Interval>(i.getMin(), i.getMax());
        }
        return nullptr;
    }

    const EmptySet* EmptySet::get()
    {
        static const EmptySet emptySet;
        return &emptySet;
    }

    EmptySet::EmptySet() {}

    const Set* EmptySet::intersectWith(const Set* i, Arena& arena) const
    {
        return get();
    }

    const Set* EmptySet::unionWith(const Set* i, Arena& arena) const
    {
        return i;
    }

    const Set* EmptySet::substract(const Set* i, Arena& arena) const
    {
        return get();
    }

    const Set* EmptySet::reverse(Arena& arena) const
    {
        return WholeSet::get();
    }

    bool EmptySet::operator ==(const Set& s) const
    {
        return &s == get();
    }

    const Set* EmptySet::clone(Arena& arena) const
    {
        return get();
    }

    std::string EmptySet::toCpp(const std::string & varName, bool inverse) const
    {
        assert(false);
        return "#error // empty set";
    }

    std::string EmptySet::toDebugString() const
    {
        return "()";
    }

    const WholeSet* WholeSet::get()
    {
        static const WholeSet wholeSet;
        return &wholeSet;
    }

    WholeSet::WholeSet() {}

    const Set* WholeSet::intersectWith(const Set* i, Arena& arena) const
    {
        return i;
    }

    const Set* WholeSet::unionWith(const Set* i, Arena& arena) const
    {
        return get();
    }

    const Set* WholeSet::substract(const Set* i, Arena& arena) const
    {
        return i->reverse(arena);
    }

    const Set* WholeSet::reverse(Arena& arena) const
    {
        return EmptySet::get();
    }

    bool WholeSet::operator ==(const Set& s) const
    {
        return &s == get();
    }

    const Set* WholeSet::clone(Arena& arena) const
    {
        return get();
    }

    std::string WholeSet::toCpp(const std::string & varName, bool inverse) const
    {
        assert(false);
        return "#error // whole set";
    }

    std::string WholeSet::toDebugString() const
    {
        return ")(";
    }

    Interval::Interval(CHARSET_TYPE min, CHARSET_TYPE max)
    {
        m_min = min;
        m_max = max;
    }

    bool Interval::intersects(const Interval &i) const
    {
        return (m_min <= i.getMax() && m_min >= i.getMin())
            || (m_max <= i.getMax() && m_max >= i.getMin())
            || (m_min <= i.getMin() && m_max >= i.getMax());
    }

    bool Interval::mergeWith(const Interval &i, Interval& merged) const
    {
        if (intersects(i))
        {
            merged = Interval(m_min<i.getMin() ? m_min : i.getMin(), m_max>i.getMax() ? m_max : i.getMax());
            return true;
        }
        else if ((m_max + 1) == i.m_min)
        {
            merged = Interval(m_min, i.m_max);
            return true;
        }
        else if ((i.m_max + 1) == m_min)
        {
            merged = Interval(i.m_min, m_max);
            return true;
        }
        return false;
    }

    const Interval* Interval::intersectWith(const Interval &i, Arena& arena) const
    {
        if (m_min <= i.getMax() && m_min >= i.getMin())
            return arena.make<Interval>(m_min, m_max > i.getMax() ? i.getMax() : m_max);
        else if (m_max <= i.getMax() && m_max >= i.getMin())
            return arena.make<Interval>(m_min < i.getMin() ? i.getMin() : m_min, m_max);
        else if (m_min <= i.getMin() && m_max >= i.getMax())
            return arena.make<Interval>(i);
        return nullptr;
    }

    const Set* Interval::unionWith(const Interval &i, Arena& arena) const
    {
        Interval merged(0, 0);
        if (mergeWith(i, merged))
            return arena.make<Interval>(merged);
        // disjoint and not adjacent
        auto multi = arena.make<MultiInterval>(arena);
        multi->addInterval(*this);
        multi->addInterval(i);
        return multi;
    }

    const Set* Interval::substract(const Interval & i, Arena& arena) const
    {
        if (getMin() > i.getMax() || getMax() < i.getMin()) // disjoined sets
        {
            return arena.make<Interval>(*this);
        }

        if (getMin() < i.getMin())
        {
            if (getMax() > i.getMax())
            {
                // two parts, neither adjacent to the other
                auto multi = arena.make<MultiInterval>(arena);
                multi->addInterval(Interval(getMin(), i.getMin() - 1));
                multi->addInterval(Interval(i.getMax() + 1, getMax()));
                return multi;
            }
            else if (getMax() >= i.getMin())
            {
                return arena.make<Interval>(getMin(), i.getMin() - 1);
            }
        }
        else if (getMax() > i.getMax())
        {
            return arena.make<Interval>(i.getMax()+1, getMax());
        }
        return EmptySet::get(); // remains nothing
    }

    const Set* Interval::intersectWith(const Set* i, Arena& arena) const
    {
        auto *interval = dynamic_cast<const Interval*>(i);
        if (interval)
        {
            auto intersect = intersectWith(*interval, arena);
            if (intersect)
                return intersect;
            return EmptySet::get();
        }
        auto *multi = dynamic_cast<const MultiInterval*>(i);
        if (multi)
        {
            auto intersect = multi->intersectWith(*this, arena);
            if (intersect)
                return intersect;
            return EmptySet::get();
        }
        auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i);
        if (multiAnti)
            return multiAnti->intersectWith(*this, arena);
        auto *whole = dynamic_cast<const WholeSet*>(i);
        if (whole)
            return clone(arena);

        return EmptySet::get();
    }

    const Set* Interval::unionWith(const Set* i, Arena& arena) const
    {
        auto *interval = dynamic_cast<const Interval*>(i);
        if (interval)
            return unionWith(*interval, arena);
        auto *multi = dynamic_cast<const MultiInterval*>(i);
        if (multi)
            return multi->unionWith(*this, arena);
        auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i);
        if (multiAnti)
            return multiAnti->unionWith(*this, arena);
        auto *whole = dynamic_cast<const WholeSet*>(i);
        if (whole)
            return WholeSet::get();

        return clone(arena);   // result of intersect with empty set
    }

    const Set* Interval::substract(const Set* i, Arena& arena) const
    {
        auto *interval = dynamic_cast<const Interval*>(i);
        if (interval)
            return substract(*interval, arena);
        auto *multi = dynamic_cast<const MultiInterval*>(i);
        if (multi)
        {
            const Set* res = arena.make<Interval>(*this);
            for (const auto& interval : multi->getIntervals())
            {
                res = res->substract(arena.make<Interval>(interval), arena);
            }
            return res;
        }
        auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i);
        if (multiAnti)
        {
            const Set* res = EmptySet::get();
            for (const auto& antiInterval : multiAnti->getIntervals())
            {
                const Set* temp = intersectWith(antiInterval, arena);
                res = res->unionWith(temp, arena);
            }
            return res;
        }
        auto *whole = dynamic_cast<const WholeSet*>(i);
        if (whole)
            return EmptySet::get();

        return clone(arena);
    }

    const Set* Interval::reverse(Arena& arena) const
    {
        auto anti = arena.make<MultiAntiInterval>(arena);
        anti->addInterval(*this);
        return anti;
    }

    bool Interval::operator==(const Set & s) const
    {
        auto* interval = dynamic_cast<const Interval*>(&s);
        if (interval)
        {
            return getMin() == interval->getMin() && getMax() == interval->getMax();
        }
        auto* multiInterval = dynamic_cast<const MultiInterval*>(&s);
        if (multiInterval && multiInterval->getIntervals().size()==1)
        {
            return operator==(*multiInterval->getIntervals().begin());
        }
        return false;
    }

    const Set* Interval::clone(Arena& arena) const
    {
        return arena.make<Interval>(m_min, m_max);
    }

    std::string Interval::toCpp(const std::string & varName, bool inverse) const
    {
        std::string str;
        if (getMin() == getMax())
        {
            str = varName + (inverse ? "!=" : "==");
            str += char2stringExpr(getMax());
        }
        else
        {
            str = varName + (inverse ? "<" : ">=");
            str += char2stringExpr(getMin());
            str += inverse ? "||" : "&&";
            str += varName + (inverse ? ">" : "<=");
            str += char2stringExpr(getMax());
        }
        return str;
    }

    std::string Interval::toDebugString() const
    {
        std::string str;
        if (m_min == m_max)
        {
            str = char2stringExpr(m_min);
        }
        else
        {
            str += "[";
            str += char2stringExpr(m_min);
            str += "-";
            str += char2stringExpr(m_max);
            str += "]";
        }
        return str;
    }

    MultiInterval::MultiInterval(Arena& arena)
        :m_intervals(arena.resource())
    {
    }

    MultiInterval::MultiInterval(const MultiInterval &m, Arena& arena)
        :m_intervals(m.m_intervals, arena.resource())
    {
    }

    MultiInterval::MultiInterval(std::initializer_list<Interval> intervals)
    {
        for (const auto& interval : intervals)
            addInterval(interval);
    }

    void MultiInterval::addInterval(const Interval &i)
    {
        for (auto iter=m_intervals.begin();iter!=m_intervals.end();iter++)
        {
            Interval merged(0, 0);
            if (iter->mergeWith(i, merged))
            {
                m_intervals.erase(iter);
                addInterval(merged);
                return;
            }
        }
        m_intervals.insert(i);
    }

	void MultiInterval::addInterval(const std::pmr::set<Interval>& i)
	{
		for (const auto& inter : i)
		{
			addInterval(inter);
		}
	}

    const Set* MultiInterval::intersectWith(const Interval &i, Arena& arena) const
    {
        auto multi = arena.make<MultiInterval>(arena);
        for (const auto& interval : m_intervals)
        {
            auto intersect = interval.intersectWith(i, arena);
            if (intersect)
                multi->addInterval(*intersect);
        }
        auto interval = convertToInterval(multi, arena);
        if (interval)
            return interval;
        else if (multi->getIntervals().size())
            return multi;
        else
            return nullptr;
    }

    const Set* MultiInterval::unionWith(const Interval &i, Arena& arena) const
    {
        auto multi = arena.make<MultiInterval>(*this, arena);
        multi->addInterval(i);
        auto interval = convertToInterval(multi, arena);
        if (interval)
            return interval;
        return multi;
    }

    const Set* MultiInterval::intersectWith(const Set* i, Arena& arena) const
    {
        if (i == EmptySet::get())
            return i;
        else if (i == WholeSet::get())
            return clone(arena);

        auto multi = arena.make<MultiInterval>(arena);
        const Set* res = multi;
        if (auto *interval = dynamic_cast<const Interval*>(i))
        {
            for (const auto& part : m_intervals)
            {
                auto intersect = interval->intersectWith(part, arena);
                if (intersect)
                    multi->addInterval(*intersect);
            }
        }
        else if (auto *multiI = dynamic_cast<const MultiInterval*>(i))
        {
            for (const auto& part1 : m_intervals)
            {
                for (const auto& part2 : multiI->m_intervals)
                {
                    auto intersect = part1.intersectWith(part2, arena);
                    if (intersect)
                        multi->addInterval(*intersect);
                }
            }
        }
        if (auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            for (const auto& inter : m_intervals)
            {
                const Set* rest = arena.make<Interval>(inter);
                for (const auto& anti : multiAnti->getIntervals())
                {
                    rest = rest->substract(arena.make<Interval>(anti), arena);
                }
                res = res->unionWith(rest, arena);
            }
        }

        auto set = convertToInterval(res, arena);
        if (set)
            return set;
        auto *resMulti = dynamic_cast<const MultiInterval*>(res);
        if (resMulti && resMulti->getIntervals().size())
            return res;
        else
            return EmptySet::get();
    }

    const Set* MultiInterval::unionWith(const Set* i, Arena& arena) const
    {
        if (auto *interval = dynamic_cast<const Interval*>(i))
            return unionWith(*interval, arena);
        else if (auto *multi = dynamic_cast<const MultiInterval*>(i))
        {
            auto res = arena.make<MultiInterval>(*this, arena);
            for (const auto& part : multi->m_intervals)
                res->addInterval(part);
            auto set = convertToInterval(res, arena);
            if (set)
                return set;
            else if (res->getIntervals().size())
                return res;
        }
        else if (auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            const Set* res = EmptySet::get();
            for (const auto& antiInterval : multiAnti->getIntervals())
            {
                auto temp = antiInterval.substract(arena.make<MultiInterval>(*this, arena), arena);
                res = res->unionWith(temp, arena);
            }
            return res->reverse(arena);
        }
        else if (i == WholeSet::get())
            return WholeSet::get();

        return EmptySet::get();
    }

    const Set* MultiInterval::substract(const Set* i, Arena& arena) const
    {
        if (auto *interval = dynamic_cast<const Interval*>(i))
        {
            const Set* res = EmptySet::get();
            for (const auto& inter : getIntervals())
            {
                auto temp = inter.substract(*interval, arena);
                res = res->unionWith(temp, arena);
            }
            return res;
        }
        else if (auto *multi = dynamic_cast<const MultiInterval*>(i))
        {
            const Set* res = EmptySet::get();
            for (const auto& interval : multi->getIntervals())
            {
                const Set* res2 = EmptySet::get();
                for (const auto& inter : getIntervals())
                {
                    auto temp = inter.substract(interval, arena);
                    res2 = res2->unionWith(temp, arena);
                }
                if (res != EmptySet::get())
                    res = res->intersectWith(res2, arena);
                else
                    res = res2;
            }
            return res;
        }
        else if (auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            const Set* res = EmptySet::get();
            for (const auto& antiInterval : multiAnti->getIntervals())
            {
                const Set* temp = intersectWith(antiInterval, arena);
                res = res->unionWith(temp, arena);
            }
            return res;
        }
        else if (i == WholeSet::get())
            return EmptySet::get();

        return clone(arena);
    }

    const Set* MultiInterval::reverse(Arena& arena) const
    {
        auto anti = arena.make<MultiAntiInterval>(arena);
        for (const auto& interval : getIntervals())
        {
            anti->addInterval(interval);
        }
        return anti;
    }

    bool MultiInterval::operator==(const Set & s) const
    {
        if (auto* multiInterval = dynamic_cast<const MultiInterval*>(&s))
        {
            if (multiInterval && getIntervals().size() != multiInterval->getIntervals().size())
                return false;
            auto iter1 = m_intervals.begin();
            auto iter2 = multiInterval->m_intervals.begin();
            for (
                ; iter1 != m_intervals.end()
                ; iter1++, iter2++)
            {
                if (!iter1->operator==(*iter2))
                    return false;
            }
            return true;
        }
        else if (auto* interval = dynamic_cast<const Interval*>(&s))
        {
            if (getIntervals().size() != 1)
                return false;
            return m_intervals.begin()->operator==(*interval);
        }
        return false;
    }

    const Set* MultiInterval::clone(Arena& arena) const
    {
        return arena.make<MultiInterval>(*this, arena);
    }

    std::string MultiInterval::toCpp(const std::string & varName, bool inverse) const
    {
        int cpt = 0;
        std::string str;
        // the intervals are positive conditions: the list is negated to test that the character is not in the set
        if (inverse)
            str += "!(";
        for (const auto& interval : getIntervals())
        {
            if (cpt)
                str += "||";
            str += "(";
            str += interval.toCpp(varName, false);
            str += ")";
            cpt++;
        }
        if (inverse)
            str += ")";
        return str;
    }

    std::string MultiInterval::toDebugString() const
    {
		if (m_intervals.size() == 1)
		{
			return (*m_intervals.begin()).toDebugString();
		}
        std::string str="{";
        int cpt = 0;
        for (const auto& inter : m_intervals)
        {
            if (cpt>0)
                str += ",";
            str += inter.toDebugString();
            cpt++;
        }
        str += "}";
        return str;
    }

    MultiAntiInterval::MultiAntiInterval(Arena& arena)
        :m_intervals(arena.resource())
    {
    }

    MultiAntiInterval::MultiAntiInterval(const MultiAntiInterval &m, Arena& arena)
        :m_intervals(m.m_intervals, arena.resource())
    {
    }

    void MultiAntiInterval::addInterval(const Interval &i)
    {
        for (auto iter = m_intervals.begin(); iter != m_intervals.end();iter++)
        {
            Interval merged(0, 0);
            if (iter->mergeWith(i, merged))
            {
                m_intervals.erase(iter);
                addInterval(merged);
                return;
            }
        }
        m_intervals.insert(i);
    }

    const Set* MultiAntiInterval::intersectWith(const Interval &i, Arena& arena) const
    {
        const Set* res = arena.make<Interval>(i);
        for (const auto& antiInterval : m_intervals)
        {
            res = res->substract(arena.make<Interval>(antiInterval), arena);
        }
        return res;
    }

    const Set* MultiAntiInterval::unionWith(const Interval &i, Arena& arena) const
    {
        const Set* rest = EmptySet::get();
        for (const auto& antiInterval : m_intervals)
        {
            auto res = antiInterval.substract(i, arena);
            rest = rest->unionWith(res, arena);
        }
        auto res = arena.make<MultiAntiInterval>(arena);
        auto *interval = dynamic_cast<const Interval*>(rest);
        if (interval)
        {
            res->addInterval(*interval);
            return res;
        }
        auto *multi = dynamic_cast<const MultiInterval*>(rest);
        if (multi)
        {
            for (const auto& interval : multi->getIntervals())
            {
                res->addInterval(interval);
            }
            return res;
        }
        return res;
    }

    const Set* MultiAntiInterval::intersectWith(const Set* i, Arena& arena) const
    {
        if (auto *interval = dynamic_cast<const Interval*>(i))
        {
            return intersectWith(*interval, arena);
        }
        else if (auto *multi = dynamic_cast<const MultiInterval*>(i))
        {
            const Set* res = arena.make<MultiAntiInterval>(*this, arena);
            for (const auto& interval : multi->getIntervals())
            {
                res = res->intersectWith(arena.make<Interval>(interval), arena);
            }
            return res;
        }
        else if (auto *antiMulti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            const Set* res = arena.make<MultiAntiInterval>(*this, arena);
            for (const auto& interval : antiMulti->getIntervals())
            {
                res = res->unionWith(arena.make<Interval>(interval), arena);
            }
            return res;
        }
        else if (i == WholeSet::get())
            return i;

        return EmptySet::get(); // should never happen
    }

    const Set* MultiAntiInterval::unionWith(const Set* i, Arena& arena) const
    {
        if (auto *interval = dynamic_cast<const Interval*>(i))
        {
            return unionWith(*interval, arena);
        }
        else if (auto *multi = dynamic_cast<const MultiInterval*>(i))
        {
            const Set* res = arena.make<MultiAntiInterval>(*this, arena);
            for (const auto& interval : multi->getIntervals())
            {
                res = res->unionWith(arena.make<Interval>(interval), arena);
            }
            return res;
        }
        else if (auto *antiMulti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            const Set* res = arena.make<MultiAntiInterval>(*this, arena);
            for (const auto& interval : antiMulti->getIntervals())
            {
                res = res->intersectWith(arena.make<Interval>(interval), arena);
            }
            return res;
        }
        else if (i == WholeSet::get())
            return WholeSet::get();

        return clone(arena);
    }

    const Set* MultiAntiInterval::substract(const Set* i, Arena& arena) const
    {
        if (auto *interval = dynamic_cast<const Interval*>(i))
        {
            const Set* res = i;
            for (const auto& inter : getIntervals())
            {
                res = res->unionWith(arena.make<Interval>(inter), arena);
            }
            return res->reverse(arena);
        }
        else if (auto *multi = dynamic_cast<const MultiInterval*>(i))
        {
            const Set* res = i;
            for (const auto& inter : getIntervals())
            {
                res = res->unionWith(arena.make<Interval>(inter), arena);
            }
            return res->reverse(arena);
        }
        else if (auto *multiAnti = dynamic_cast<const MultiAntiInterval*>(i))
        {
            return multiAnti->reverse(arena)->substract(this->reverse(arena), arena);
        }
        else if (i == WholeSet::get())
            return EmptySet::get();

        return clone(arena);
    }

    const Set* MultiAntiInterval::reverse(Arena& arena) const
    {
        auto multi = arena.make<MultiInterval>(arena);
        for (const auto& interval : getIntervals())
        {
            multi->addInterval(interval);
        }
        return multi;
    }

    bool MultiAntiInterval::operator==(const Set & s) const
    {
        if (auto* interval = dynamic_cast<const MultiAntiInterval*>(&s))
        {
            if (getIntervals().size() != interval->getIntervals().size())
                return false;

            auto iter1 = m_intervals.begin();
            auto iter2 = interval->m_intervals.begin();
            for (
                ; iter1 != m_intervals.end()
                ; iter1++, iter2++)
            {
                if (!iter1->operator==(*iter2))
                    return false;
            }
            return true;
        }
        return false;
    }

    const Set* MultiAntiInterval::clone(Arena& arena) const
    {
        return arena.make<MultiAntiInterval>(*this, arena);
    }

    std::string MultiAntiInterval::toCpp(const std::string & varName, bool inverse) const
    {
        int cpt = 0;
        std::string str;
        // the intervals are positive conditions: the list is negated to test that the character is in the set (not in an excluded interval)
        if (!inverse)
            str += "!(";
        for (const auto& interval : getIntervals())
        {
            if (cpt)
                str += "||";
            str += "(";
            str += interval.toCpp(varName, false);
            str += ")";
            cpt++;
        }
        if (!inverse)
            str += ")";
        return str;
    }

    std::string MultiAntiInterval::toDebugString() const
    {
        std::string str = "}";
        int cpt = 0;
        for (const auto& inter : m_intervals)
        {
            if (cpt>0)
                str += ",";
            str += inter.toDebugString();
            cpt++;
        }
        str += "{";
        return str;
    }

    ///////////////////////////////////////////////////////////////
    //	class PositionSet

    class PositionSetBreaker
    {
        CharValueNode*    toIgnore;   // current value
        std::vector<std::pair<PositionSet, PositionSet>>    result;     // pair of (position set, expression)

        const PositionSet& set2break;
        Arena& arena;
    public:
        PositionSetBreaker(const PositionSet& set, Arena& arena_)
            :set2break(set), arena(arena_)
        {}
        std::vector<std::pair<PositionSet, PositionSet>> run()
        {
            result.clear();
            for (auto *pos : set2break)
            {
                if (pos->getValuesSet() == EmptySet::get())
                    continue;
                toIgnore = pos;
                searchIntersect(pos, pos, set2break.begin());
            }
            // optimize the last result element (remove a condition if possible)
            const Set* lastSet = nullptr;
            const Set* firstSets = EmptySet::get();
            int cpt = 0;
            for (auto iter = result.rbegin()
                ; iter != result.rend()
                ; iter++)
            {
                if (cpt)
                {
                    firstSets = firstSets->unionWith((*iter).second.intersectAll(arena), arena);
                }
                else
                {
                    lastSet = (*iter).second.intersectAll(arena);
                }
                cpt++;
            }
            if (lastSet && *lastSet->reverse(arena) == *firstSets)
            {
                // transform the last element in an "else"
                auto& last = *result.rbegin();
                last.second.clear();
            }
            return result;
        }

    private:
        void searchIntersect( const PositionSet& set, const PositionSet& expr, PositionSet::iterator next )
        {
            while (next!=set2break.end() && (toIgnore==*next || (*next)->getValuesSet()==EmptySet::get()))
                next++;
            auto intersectSet = set.intersectAll(arena);
            auto iter2 = next;
            while (iter2 != set2break.end())
            {
                auto pos = *iter2;
                iter2++;
                const auto set_and_pos = set.with(pos);
                auto intersectTotal = intersectSet->intersectWith(pos->getValuesSet(), arena);
                if (intersectTotal == EmptySet::get())
                    continue;
                auto set_isIn_pos = (*intersectSet == *intersectTotal);
                auto pos_isIn_set = (*pos->getValuesSet() == *intersectTotal);

                // 1 - treat the intersection part
                searchIntersect(set_and_pos, pos_isIn_set?pos: (set_isIn_pos?expr: set_and_pos), iter2);

                // 2 - treat the parts of the 2 sets that are not common
                if (set_isIn_pos)
                {
                    if (!pos_isIn_set)
                        searchIntersect(set_and_pos.removeEachIn(intersectTotal, arena), pos, iter2);
                    return;
                }
                else if (!pos_isIn_set)
                {
                    searchIntersect(set_and_pos.removeEachIn(intersectTotal, arena), pos, iter2);
                }
                searchIntersect(set_and_pos, pos, iter2);
                return;
            }
            for (const auto& pair : result)
            {
                auto& existingSet = pair.first;
                if (set == existingSet)
                    return;
            }
            if (expr.hasOnlySingleChar(arena))
                result.insert(result.cbegin(), std::move(std::pair<PositionSet, PositionSet>(set, expr)));
            else
                result.emplace_back(set, expr);
        }
    };

    std::vector<std::pair<PositionSet, PositionSet>> PositionSet::BreakByPositionSet(Arena& arena)
    {
        PositionSetBreaker  breaker(*this, arena);
        return breaker.run();
    }

    int PositionSet::getAcceptLexId() const
    {
        auto minLex = -1;
        for (auto *val : *this)
        {
            auto lex = val->getAcceptLexId();
            if ((minLex == -1 || lex < minLex) && lex>=0)
                minLex = lex;
        }
        return minLex;
    }

    std::string PositionSet::toDebugString() const
    {
        std::string debug;
        for (auto *val : *this)
        {
            if (debug.size())
                debug += "&&";
            debug += val->toDebugString();
        }
        return debug;
    }

    std::string PositionSet::toDebugIdList() const
    {
        std::string debug;
        for (auto *val : *this)
        {
            debug += "#";
            debug += std::to_string(val->getId());
            debug += " ";
        }
        return debug;
    }

    const Set* PositionSet::intersectAll(Arena& arena) const
    {
        const Set* set = nullptr;
        for (auto *val : *this)
        {
            if (set)
                set = set->intersectWith(val->getValuesSet(), arena);
            else
                set = val->getValuesSet();
        }
        if (set)
            return set;
        return EmptySet::get();
    }

    PositionSet PositionSet::removeEachIn(const Set* set, Arena& arena) const
    {
        PositionSet ret;
        for (auto *val : *this)
        {
            if (val->getValuesSet()->substract(set, arena) == EmptySet::get())
                continue;
            ret.insert(val);
        }
        return ret;
    }

    bool PositionSet::operator==(const PositionSet & s) const
    {
        if (size() != s.size())
            return false;
        auto iter1 = begin();
        auto iter2 = s.begin();
        for (; iter1 != end(); iter1++, iter2++)
        {
            if (*iter1 != *iter2)
                return false;
        }
        return true;
    }

    PositionSet & PositionSet::operator=(PositionSet&& set)
    {
        *(std::pmr::set<CharValueNode*>*)this = std::move(set);
        return *this;
    }

    bool PositionSet::hasOnlySingleChar(Arena& arena) const
    {
        auto set = intersectAll(arena);
        if (auto interval = dynamic_cast<const Interval*>(set))
        {
            return interval->getMin() == interval->getMax();
        }
        if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
        {
            if (multiInterval->getIntervals().size() != 1)
                return false;
            auto interval = *multiInterval->getIntervals().begin();
            return interval.getMin() == interval.getMax();
        }
        return false;
    }

    CharValueNode::CharValueNode(Arena& arena)
        :BaseLexerTreeNode(arena)
    {
        id = nextId;
        nextId++;
    }

    int CharValueNode::getAcceptLexId() const
    {
        // by default:
        return -1;
    }
    int CharValueNode::getId() const
    {
        return id;
    }
    int CharValueNode::nextId = 0;
}
