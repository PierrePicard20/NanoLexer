// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#pragma warning(disable:4503)

#include <string>
#include <fstream>
#include <memory.h>
#include <stdio.h>
#include <cassert>
#include <limits>
#include <queue>
#include <algorithm>

#include "LexerBuilder.h"

#ifdef TRACE_EXPREG
std::fstream	trace_expreg;
#endif

#define INDENT		for (int z=0;z<indent;z++) {scode << "    ";}

namespace RegularExpression
{
    namespace
    {
        // the characters are 0 .. alphabetEnd-1
        constexpr int alphabetEnd = (int)MAX_CHAR + 1;

        // The intervals of a set of single characters or of a MultiInterval.
        std::vector<Interval> intervalsOf(const Set* set)
        {
            if (auto interval = dynamic_cast<const Interval*>(set))
                return { *interval };
            if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
                return { multiInterval->getIntervals().begin(), multiInterval->getIntervals().end() };
            return {};
        }

        // true if the set is made of separate single characters: one case of a switch each
        bool isSingleChars(const Set* set)
        {
            auto intervals = intervalsOf(set);
            if (intervals.empty())
                return false;
            for (const auto& interval : intervals)
                if (interval.getMin() != interval.getMax())
                    return false;
            return true;
        }

        // Adds to 'bounds' the first character of each interval of the set and the character after it.
        void addBounds(const Set* set, std::set<int>& bounds)
        {
            const std::pmr::set<Interval>* intervals = nullptr;
            if (auto interval = dynamic_cast<const Interval*>(set))
            {
                bounds.insert(interval->getMin());
                bounds.insert(interval->getMax() + 1);
            }
            else if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
                intervals = &multiInterval->getIntervals();
            else if (auto antiInterval = dynamic_cast<const MultiAntiInterval*>(set))
                intervals = &antiInterval->getIntervals();
            if (intervals)
            {
                for (const auto& interval : *intervals)
                {
                    bounds.insert(interval.getMin());
                    bounds.insert(interval.getMax() + 1);
                }
            }
        }

        // Adds the intervals [first, last] to a MultiInterval or a MultiAntiInterval.
        template <typename MultiSet>
        const Set* addIntervals(MultiSet* set, const std::vector<std::pair<int, int>>& intervals)
        {
            for (const auto& [first, last] : intervals)
                set->addInterval(Interval((CHARSET_TYPE)first, (CHARSET_TYPE)last));
            return set;
        }

        // The set of the characters of the intervals [first, last] given, in increasing order and separate: an interval
        // or a MultiInterval.
        const Set* makeIntervals(const std::vector<std::pair<int, int>>& intervals, Arena& arena)
        {
            if (intervals.size() == 1)
                return arena.make<Interval>((CHARSET_TYPE)intervals[0].first, (CHARSET_TYPE)intervals[0].second);
            return addIntervals(arena.make<MultiInterval>(arena), intervals);
        }

        // The set of the characters of the intervals [first, last] given, in increasing order and separate. The
        // smallest representation is chosen: an interval, the intervals, or all the characters but some intervals.
        const Set* makeSet(const std::vector<std::pair<int, int>>& intervals, Arena& arena)
        {
            std::vector<std::pair<int, int>> complement;
            int next = 0;
            for (const auto& [first, last] : intervals)
            {
                if (first > next)
                    complement.emplace_back(next, first - 1);
                next = last + 1;
            }
            if (next < alphabetEnd)
                complement.emplace_back(next, alphabetEnd - 1);
            if (complement.empty())
                return WholeSet::get();
            if (complement.size() < intervals.size())
            {
                return addIntervals(arena.make<MultiAntiInterval>(arena), complement);
            }
            return makeIntervals(intervals, arena);
        }
    }

    bool contains(const Set* set, int c)
    {
        auto in = [c](const std::pmr::set<Interval>& intervals) {
            for (const auto& interval : intervals)
                if (interval.getMin() <= c && c <= interval.getMax())
                    return true;
            return false;
        };
        if (auto interval = dynamic_cast<const Interval*>(set))
            return interval->getMin() <= c && c <= interval->getMax();
        if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
            return in(multiInterval->getIntervals());
        if (auto antiInterval = dynamic_cast<const MultiAntiInterval*>(set))
            return !in(antiInterval->getIntervals());
        if (set == WholeSet::get())
            return true;
        assert(set == EmptySet::get());
        return false;
    }

    //////////////////////////////////////////////////////////////////////////
    //  LargeSets

    std::string LargeSets::condition(const Set* set, const std::string& varName)
    {
        // the intervals of the set, or the ones its complement excludes
        const std::pmr::set<Interval>* intervals = nullptr;
        bool inverse = false;
        if (auto multiInterval = dynamic_cast<const MultiInterval*>(set))
            intervals = &multiInterval->getIntervals();
        else if (auto antiInterval = dynamic_cast<const MultiAntiInterval*>(set))
        {
            intervals = &antiInterval->getIntervals();
            inverse = true;
        }
        if (!intervals || intervals->size() <= largeSetThreshold)
            return "";
        std::vector<std::pair<int, int>> bounds;
        for (const auto& interval : *intervals)
            bounds.emplace_back((int)interval.getMin(), (int)interval.getMax());
        auto [iter, added] = m_ids.emplace(std::move(bounds), (int)m_tables.size());
        if (added)
            m_tables.push_back(&iter->first);
        return std::string(inverse ? "!" : "") + "_nl_inSet(_nl_set" + std::to_string(iter->second) + ", " + varName + ")";
    }

    std::string LargeSets::toCpp() const
    {
        if (m_tables.empty())
            return "";
        constexpr int perLine = 8;
        std::ostringstream scode;
        scode << R"(

        // Large sets (more than )" << largeSetThreshold << R"( intervals): each one is the table of its intervals of code points, in
        // increasing order, shared by every transition on the set or on its complement.
        struct _nl_Interval
        {
            int first;
            int last;
        };
)";
        for (size_t t = 0; t < m_tables.size(); t++)
        {
            const auto& intervals = *m_tables[t];
            scode << "        static constexpr _nl_Interval _nl_set" << t << "[] = {";
            for (size_t i = 0; i < intervals.size(); i++)
            {
                scode << ((i % perLine) ? " " : "\n            ") << "{" << char2stringExpr((CHARSET_TYPE)intervals[i].first) << ", "
                      << char2stringExpr((CHARSET_TYPE)intervals[i].second) << "}" << ((i + 1 < intervals.size()) ? "," : "");
            }
            scode << "\n        };\n";
        }
        scode << R"(
        // True when c is in the table: a binary search. A value out of 0-0x10FFFF is in no table.
        template <std::size_t _nl_N>
        static constexpr bool _nl_inSet(const _nl_Interval (&_nl_set)[_nl_N], int _nl_c)
        {
            std::size_t _nl_low = 0;
            std::size_t _nl_high = _nl_N;  // the intervals before _nl_low end before c, those from _nl_high start after it
            while (_nl_low < _nl_high)
            {
                std::size_t _nl_mid = _nl_low + (_nl_high - _nl_low) / 2;
                if (_nl_c < _nl_set[_nl_mid].first)
                    _nl_high = _nl_mid;
                else if (_nl_c > _nl_set[_nl_mid].last)
                    _nl_low = _nl_mid + 1;
                else
                    return true;
            }
            return false;
        })";
        return scode.str();
    }

    //////////////////////////////////////////////////////////////////////////
    //  GiveBack

    std::optional<GiveBack> GiveBack::of(const BaseLexerTreeNode& r, const BaseLexerTreeNode& s)
    {
        if (auto length = s.fixedLength())
            return GiveBack{ Kind::back, *length };
        if (auto length = r.fixedLength())
            return GiveBack{ Kind::keep, *length };
        return std::nullopt;
    }

    std::string GiveBack::toDebugString() const
    {
        return ((kind == Kind::back) ? " back " : " keep ") + std::to_string(length);
    }

    std::string GiveBack::toCpp(const std::string& state, const std::string& matchStart) const
    {
        std::string repeat = (length > 1) ? "for (int _nl_i = 0; _nl_i < " + std::to_string(length) + "; _nl_i++) " : "";
        if (kind == Kind::back)
            return repeat + state + "_nl_unget();";
        // back to the beginning of the match, then r is read again
        return "while (" + state + "_nl_nbRead > " + matchStart + ") " + state + "_nl_unget(); " + repeat + state + "_nl_get();";
    }

    //////////////////////////////////////////////////////////////////////////
    //  State

    State::State(short id, short acceptLex, short acceptLexAtEnd)
    {
        m_ident = id;
        m_idLexAccepted = acceptLex;
        m_idLexAtEnd = acceptLexAtEnd;
        m_nbRef = 0;
    }

    std::string State::toDebugString(const EmissionContext& ctx) const
    {
        // what a rule r/s gives back, " back N" or " keep N"
        auto trailingStr = [&](int idLex) {
            auto giveBack = ctx.findGiveBack(idLex);
            return giveBack ? giveBack->toDebugString() : std::string();
        };
        // "push <Context>" for a pushing rule, followed in the main context by the rule accepted once the push succeeds
        auto pushStr = [&](int idLex, bool atEnd = false) {
            std::string str = "push " + ctx.pushCtx.find(idLex)->second->getName() + (atEnd ? "" : trailingStr(idLex));
            if (ctx.isMainContext)
                str += " accept " + std::to_string(idLex);
            return str;
        };
        // where a plain rule of a pushed context goes: with two initial states, the next match chooses
        const std::string startStr = ctx.testsLineStart ? "start" : "s0";
        std::string debug = "s";
        debug += std::to_string(GetId());
        debug += ":";
        for (const auto& pair : getTransitions())
        {
            auto *set = pair.first;
            auto *nextState = pair.second;
            debug += (set == WholeSet::get()) ? "else" : set->toDebugString();
            if (nextState->getTransitions().size())
            {
                debug += "->s";
                debug += std::to_string(nextState->GetId());
            }
            else if (ctx.isPush(nextState->getIdLexAccepted()))
            {
                debug += "->" + pushStr(nextState->getIdLexAccepted());
            }
            else if (ctx.isPop(nextState->getIdLexAccepted()))
            {
                debug += "->pop" + trailingStr(nextState->getIdLexAccepted());
            }
            else if (!ctx.isMainContext)
            {
                // a plain rule of a pushed context goes back to the start state of its context
                debug += "->" + startStr + trailingStr(nextState->getIdLexAccepted());
            }
            else if (nextState->getIdLexAccepted()>=0)
            {
                debug += "->accept ";
                debug += std::to_string(nextState->getIdLexAccepted()) + trailingStr(nextState->getIdLexAccepted());
            }
            else
            {
                assert(false);
            }
            debug += ";";
        }
        // a rule r$ at the end of the input: nothing to give back
        if (getIdLexAtEnd() >= 0)
        {
            debug += "eof->";
            if (ctx.isPush(getIdLexAtEnd()))
                debug += pushStr(getIdLexAtEnd(), true);
            else if (ctx.isPop(getIdLexAtEnd()))
                debug += "pop";
            else
                debug += ctx.isMainContext ? "accept " + std::to_string(getIdLexAtEnd()) : startStr;
            debug += ";";
        }
        if (getIdLexAccepted() >= 0)
        {
            if (ctx.isPush(getIdLexAccepted()))
            {
                debug += "else->" + pushStr(getIdLexAccepted());
            }
            else if (!ctx.isPop(getIdLexAccepted()))
            {
                if (!ctx.isMainContext)
                {
                    debug += "else->" + startStr + trailingStr(getIdLexAccepted());
                }
                else
                {
                    debug += "else->accept ";
                    debug += std::to_string(getIdLexAccepted()) + trailingStr(getIdLexAccepted());
                }
            }
            else
                debug += "else->pop" + trailingStr(getIdLexAccepted());
            debug += ";";
        }
        return debug;
    }

    void State::printAction(const EmissionContext& ctx, std::ostringstream& scode, int idLex, bool afterCondition, bool atEnd) const
    {
        auto iterCtx = ctx.pushCtx.find(idLex);
        auto mustPush = iterCtx != ctx.pushCtx.end();
        auto mustReturn = ctx.isPop(idLex);
        auto iterOnMatch = ctx.id2OnMatchCode.find(idLex);
        std::string onMatch = (iterOnMatch != ctx.id2OnMatchCode.end()) ? iterOnMatch->second : "";
        // a rule r/s first gives s back: the action, the push and the pop see r as the end of the match. The block makes
        // a single statement of it all
        auto giveBack = atEnd ? nullptr : ctx.findGiveBack(idLex);
        if (giveBack)
            scode << "{" << giveBack->toCpp("", ctx.isMainContext ? "0" : "_nl_matchStart") << " ";
        // a rule either pushes or pops (one action per expression): a pushing rule never returns from its context
        if (mustPush)
        {
            if (ctx.isMainContext)
            {
                scode << "if (" << iterCtx->second->getMethodName() << "()){ _nl_lexer->_nl_accept((Lexeme)" << idLex << "); return true;}else";
                // s given back, the last accept may be further than the current position: lex() would not see that it
                // has to roll back. At the end of the input, it may be at the current position: the rollback still has to
                // undo the effects of the pushed context
                if (giveBack || atEnd)
                    scode << "{if (_nl_lexemeFound()){ *this = _nl_lexer->_nl_saved; return true;} " << (ctx.withOnFailure ? "goto _nl_fail;}" : "return false;}");
                else if (ctx.withOnFailure)
                    scode << "{if (_nl_lexemeFound()) return true; goto _nl_fail;}";
                else
                    scode << " return _nl_lexemeFound();";
            }
            else
            {
                // the action of the pushing rule runs only once the pushed context has returned successfully
                if (onMatch.empty())
                    scode << "if (" << iterCtx->second->getMethodName() << "()) goto _nl_state0; else " << (ctx.withOnFailure ? " goto _nl_fail;" : " return false;");
                else
                    scode << "if (" << iterCtx->second->getMethodName() << "()){" << onMatch << "goto _nl_state0;} else " << (ctx.withOnFailure ? " goto _nl_fail;" : " return false;");
            }
        }
        else if (ctx.isMainContext)
        {
            // the only rule whose code is two statements
            scode << (afterCondition ? "{" : "") << "_nl_lexer->_nl_accept((Lexeme)" << idLex << "); return true;" << (afterCondition ? "}" : "");
        }
        else if (mustReturn)
        {
            if (onMatch.empty())
                scode << "return true;";
            else
                scode << "{" << onMatch << "return true;}";
        }
        else
        {
            // c is the last character of the match: the next match starts with the next character
            if (onMatch.empty())
                scode << "goto _nl_state0;";
            else
                scode << "{" << onMatch << "goto _nl_state0;}";
        }
        if (giveBack)
            scode << "}";
    }

    bool State::isRemembered(const EmissionContext& ctx) const
    {
        return ctx.canRollbackTo(getIdLexAccepted())
            && std::any_of(m_transitions.begin(), m_transitions.end(), [](const auto& transition) { return transition.second->getIdLexAccepted() < 0; });
    }

    std::string State::toCpp(const EmissionContext& ctx) const
    {
        std::ostringstream scode;
        int indent = 3;     // of the code; the labels are one level less
        int singleCharCount = 0;
        int otherSetCount = 0;
        auto giveBack = (getIdLexAccepted() >= 0) ? ctx.findGiveBack(getIdLexAccepted()) : nullptr;
        auto isPush = ctx.isPush(getIdLexAccepted());
        // a rule r/s whose match ends in this state runs its action, push or pop here; a plain rule of the main context
        // is accepted on entering the state
        auto givesBack = giveBack && (!ctx.isMainContext || isPush);

        // state0 is the label of the initial state, targeted by any transition to it and, in a sub context, after each
        // match that does not pop
        bool declareC = false;
        if (GetId() == 0)
        {
            // with code to run at the start of a match, a transition to state 0 goes on inside a match: it has a label of
            // its own, after this code
            auto continues = ctx.withStartCode() && isReferenced();
            auto withLabel = ctx.withState0 || (isReferenced() && !ctx.withStartCode());
            declareC = !withLabel && !continues && !ctx.testsLineStart;   // no goto may jump over an initialization
            if (!declareC)
            {
                INDENT; scode << "int _nl_c;" << std::endl;
            }
            if (ctx.withMatchStart)
            {
                INDENT; scode << "int _nl_matchStart" << (withLabel ? ";" : " = _nl_nbRead;") << std::endl;
            }
            if (ctx.withRollback())
            {
                // the last complete match of the current attempt: its state (-1: none) and its end
                INDENT; scode << "int _nl_lastMatch = -1, _nl_lastEnd = 0;" << std::endl;
            }
            if (withLabel)
            {
                indent--;
                INDENT; scode << "_nl_state0:" << std::endl;
                indent++;
                if (ctx.withMatchStart)
                {
                    INDENT; scode << "_nl_matchStart = _nl_nbRead;" << std::endl;
                }
                if (ctx.withRollback())
                {
                    INDENT; scode << "_nl_lastMatch = -1;" << std::endl;
                }
            }
            if (ctx.testsLineStart)
            {
                INDENT; scode << "if (!_nl_atLineStart()) ";
                if (ctx.plainStart)
                    scode << "goto _nl_state" << ctx.plainStart->GetId() << ";" << std::endl;
                else
                {
                    // no rule can match here. As in any state, a character is read before the failure: the unknown text
                    // is never empty, and the main context still sees the end of the input
                    scode << (ctx.isMainContext ? "{if (_nl_get()==_nl_eofValue) goto _nl_eof; " : "{_nl_get(); ")
                          << (ctx.withOnFailure ? "goto _nl_fail;}" : "return false;}") << std::endl;
                }
            }
            if (continues)
            {
                indent--;
                INDENT; scode << "_nl_state0_continue:" << std::endl;
                indent++;
            }
        }
        else if (isReferenced())
        {
            indent--;
            INDENT; scode << "_nl_state" << GetId() << ":" << std::endl;
            indent++;
        }
        // a pushing rule is accepted only once its pushed context has returned successfully: its tentative match is not
        // an accept point, but it is remembered below
        if ((getIdLexAccepted() >= 0) && ctx.isMainContext && !isPush)
        {
            auto accept = "_nl_lexer->_nl_accept((Lexeme)" + std::to_string(getIdLexAccepted()) + ");";
            // the current state goes on for a longer match: s is given back in the saved one, restored by the rollback
            if (giveBack)
                accept += " " + giveBack->toCpp("_nl_lexer->_nl_saved.", "0");
            // the end of r does not move when s gets longer: no need to go back to it at each character of s
            if (giveBack && giveBack->kind == GiveBack::Kind::keep)
                accept = "if (getAcceptedLexeme() != (Lexeme)" + std::to_string(getIdLexAccepted()) + "){" + accept + "}";
            INDENT; scode << accept << std::endl;
            // this accept is later than the match of a pushing rule: it wins over it. Not only when a transition leads to a
            // state of afterMatch: one may be reached further, through states that are not in it
            if (ctx.withRollback())
            {
                INDENT; scode << "_nl_lastMatch = -1;" << std::endl;
            }
        }
        auto remembered = isRemembered(ctx);
        if (remembered)
        {
            INDENT; scode << "_nl_lastMatch = " << GetId() << "; _nl_lastEnd = _nl_nbRead;" << std::endl;
        }
        // back to the last complete match, if there may be one
        auto rollsBack = ctx.afterMatch.contains(this);
        const char* failure = rollsBack ? "goto _nl_rollback;" : ctx.failure();
        // What a complete match does in a pushed context, or for a pushing rule, is written once (in a pushed context, an
        // action may declare a label). The end of the input and a rollback go to it, at _nl_stateN_matched, with nothing to
        // give back: in a pushed context, _nl_c is then eof
        auto iterOnMatch = ctx.id2OnMatchCode.find(getIdLexAccepted());
        std::string onMatch = (iterOnMatch != ctx.id2OnMatchCode.end()) ? iterOnMatch->second : "";
        auto isPlain = !ctx.isMainContext && getIdLexAccepted() >= 0 && !isPush && !ctx.isPop(getIdLexAccepted());
        INDENT; if (declareC) scode << "int ";
        auto hasEnd = getIdLexAtEnd() >= 0;
        // a plain rule without action has nothing to do at the end of the input: the next match would fail there
        auto hasNothingToDo = isPlain && onMatch.empty();
        auto acceptsInPushedContext = !ctx.isMainContext && getIdLexAccepted() >= 0;
        // in a main context with a rollback, the push is tried at the end of the input too: it is the last complete match
        auto pushesAtEnd = ctx.isMainContext && isPush && ctx.withRollback();
        auto matchedAtEnd = !hasEnd && (givesBack || pushesAtEnd || (acceptsInPushedContext && !hasNothingToDo));
        auto withMatchedLabel = matchedAtEnd || remembered;
        auto printMatchedLabel = [&]() {
            if (withMatchedLabel)
            {
                indent--;
                INDENT; scode << "_nl_state" << GetId() << "_matched:" << std::endl;
                indent++;
            }
        };
        if (hasEnd)
        {
            // a rule r$: the end of the input is a line end, without any character to give back
            scode << "_nl_c = _nl_get(); if (_nl_c==_nl_eofValue) {";
            printAction(ctx, scode, getIdLexAtEnd(), false, true);
            scode << "}" << std::endl;
        }
        else if (matchedAtEnd)
        {
            // the match is complete: the end of the input ends it as another character does
            scode << "_nl_c = _nl_get(); if (_nl_c==_nl_eofValue) goto _nl_state" << GetId() << "_matched;" << std::endl;
        }
        else if (ctx.isMainContext && !rollsBack)
        {
            scode << "_nl_c = _nl_get(); if (_nl_c==_nl_eofValue) goto _nl_eof;" << std::endl;
        }
        else
        {
            scode << "_nl_c = _nl_get(); if (_nl_c==_nl_eofValue) " << failure << std::endl;
        }
        if ((GetId() == 0) && !ctx.isMainContext && ctx.withNoread)
        {
            indent--;
            INDENT; scode << "_nl_state0_noread:" << std::endl; indent++;
        }
        auto printTarget = [&](const State* nextState, bool afterCondition) {
            if (nextState->getTransitions().size())
                scode << "goto _nl_state" << nextState->GetId() << ((ctx.withStartCode() && nextState->GetId() == 0) ? "_continue;" : ";") << std::endl;
            else if (nextState->getIdLexAccepted() >= 0)
            {
                printAction(ctx, scode, nextState->getIdLexAccepted(), afterCondition);
                scode << std::endl;
            }
            else
                assert(false);
        };
        for (const auto& transition : getTransitions())
        {
            const auto* set = transition.first;
            const auto* nextState = transition.second;
            if (isSingleChars(set))
            {
                if (singleCharCount == 0)
                {
                    INDENT;
                    scode << "switch (_nl_c){" << std::endl;
                }
                INDENT;
                for (const auto& interval : intervalsOf(set))
                    scode << "case " << char2stringExpr(interval.getMin()) << ": ";
                printTarget(nextState, false);
                singleCharCount++;
            }
            else
            {
                if (otherSetCount == 0 && singleCharCount)
                {
                    INDENT; scode << "default:" << std::endl;
                }
                INDENT;
                auto withCondition = set != WholeSet::get();
                if (withCondition)
                {
                    // a large set is tested by a search in its table, emitted once for the lexer
                    auto condition = ctx.largeSets ? ctx.largeSets->condition(set, "_nl_c") : std::string();
                    scode << "if (" << (condition.empty() ? set->toCpp("_nl_c", false) : condition) << ") ";
                }
                printTarget(nextState, withCondition);
                otherSetCount++;
            }
        }
        if (singleCharCount)
        {
            INDENT; scode << "}" << std::endl;    // closes the switch
        }
        if (givesBack)
        {
            // c is not part of the match: it is given back, then s
            INDENT; scode << "_nl_unget();" << std::endl;
            printMatchedLabel();
            INDENT; printAction(ctx, scode, getIdLexAccepted(), false);
            scode << std::endl;
        }
        else if ((getIdLexAccepted() >= 0) && (isPush || ctx.isPop(getIdLexAccepted())))
        {
            // c is not part of the match: it is given back, to the pushed context or to what follows the pop
            INDENT; scode << "_nl_unget(); ";
            if (withMatchedLabel)
            {
                scode << std::endl;
                printMatchedLabel();
                INDENT;
            }
            printAction(ctx, scode, getIdLexAccepted(), false);
            scode << std::endl;
        }
        else if ((getIdLexAccepted() >= 0) && ctx.isMainContext)
        {
            // c does not matter: lex() goes back to the last accept
            INDENT; scode << "return true;" << std::endl;
        }
        else if (isPlain && ctx.withStartCode())
        {
            // c starts the next match, at its position: it is given back, after the action which still sees it
            printMatchedLabel();
            INDENT; scode << "{" << onMatch << (withMatchedLabel ? "if (_nl_c!=_nl_eofValue) " : "") << "_nl_unget(); goto _nl_state0;}" << std::endl;
        }
        else if (isPlain)
        {
            auto next = (GetId() == 0) ? "goto _nl_state0;" : "goto _nl_state0_noread;";
            printMatchedLabel();
            INDENT;
            if (onMatch.empty())
                scode << next << std::endl;
            else
            {
                scode << "{" << onMatch;
                // no character to start the next match with
                if (matchedAtEnd)
                    scode << "if (_nl_c==_nl_eofValue) " << ctx.failure() << " ";
                scode << next << "}" << std::endl;
            }
        }
        else if (!ctx.isMainContext || rollsBack)
        {
            INDENT; scode << failure << std::endl;
        }
        else
        {
            if (ctx.withOnFailure)
            {
                INDENT; scode << "if (_nl_lexemeFound()) return true; goto _nl_fail;" << std::endl;
            }
            else
            {
                INDENT; scode << "return _nl_lexemeFound();" << std::endl;
            }
        }
        return scode.str();
    }

    //////////////////////////////////////////////////////////////////////////

    LexerContext::LexerContext(const std::string& name, bool isMain, int lexemeCount, const std::set<int>& pops, const GiveBacks& giveBacks, Arena& arena)
        :m_arena(arena), m_isMain(isMain), m_pops(pops), m_giveBacks(giveBacks)
    {
        m_phead = nullptr;
        m_name = name;
        m_lexemeCount = lexemeCount;
    }

    LexerContext::LexerContext(LexerContext&& ctx) noexcept
        :m_arena(ctx.m_arena)
    {
        m_phead = ctx.m_phead; ctx.m_phead = nullptr;
        m_states = std::move(ctx.m_states);
        m_name = std::move(ctx.m_name);
        m_isMain = ctx.m_isMain;
        m_lexemeCount = ctx.m_lexemeCount; ctx.m_lexemeCount = 0;
        m_pops = std::move(ctx.m_pops);
        m_mapPush = std::move(ctx.m_mapPush);
        m_giveBacks = std::move(ctx.m_giveBacks);
        m_plainRules = std::move(ctx.m_plainRules);
        m_dfa = std::move(ctx.m_dfa);
        m_ruleCount = ctx.m_ruleCount;
        m_testsLineStart = ctx.m_testsLineStart;
        m_plainStart = ctx.m_plainStart;
    }

    void LexerContext::setExpRegList(const std::vector<BaseLexerTreeNode*>& list, const std::vector<BaseLexerTreeNode*>& plainRules)
    {
        m_phead = m_arena.make<OrNode>(m_arena, list);
        m_plainRules = plainRules;
        m_ruleCount = list.size();
        m_dfa.reset();
    }

    namespace
    {
        // The positions reached from 'positions' by a line end. The end of the input is no character: it has no class, and
        // no set contains it. It is a line end: a state where a rule r$ expects its line end accepts the rule there, the
        // first one if there are several.
        PositionSet afterLineEnd(const PositionSet& positions)
        {
            PositionSet after;
            for (auto* pos : positions)
            {
                if (dynamic_cast<const LineEndNode*>(pos))
                    after.insert(pos->getNextPos().begin(), pos->getNextPos().end());
            }
            return after;
        }
    }

    const LexerContext::Dfa& LexerContext::determinize()
    {
        if (m_dfa)
            return *m_dfa;
        m_dfa = std::make_unique<Dfa>();

#ifdef TRACE_EXPREG
        std::ofstream   traceFile;
        traceFile.open("c:\\temp\\exp_reg_tree.txt", std::ios::app);
        m_phead->trace(traceFile, 0);
        traceFile.close();
#endif

        m_phead->computeFirstPos();
        m_phead->computeLastPos();
        m_phead->computeNextPos();
        const auto &firstPos = m_phead->getFirstPos();

        // 1 - The alphabet classes: the characters are split by the bounds of the sets of every position of the context,
        // so every transition is the same for all the characters of a class. Class k is [classStart[k], classStart[k+1]-1].
        std::set<int> bounds{ 0, alphabetEnd };
        {
            std::set<CharValueNode*> visited;
            std::vector<CharValueNode*> toVisit(firstPos.begin(), firstPos.end());
            while (!toVisit.empty())
            {
                auto* pos = toVisit.back();
                toVisit.pop_back();
                if (!visited.insert(pos).second)
                    continue;
                addBounds(pos->getValuesSet(), bounds);
                toVisit.insert(toVisit.end(), pos->getNextPos().begin(), pos->getNextPos().end());
            }
        }
        auto& classStart = m_dfa->classStart;
        classStart.assign(bounds.begin(), std::prev(bounds.end()));
        const int classCount = (int)classStart.size();

        // 2 - The followpos construction: one state per set of positions
        auto& dfa = m_dfa->states;
        std::map<PositionSet, int> positions2state;
        auto acceptAtEnd = [](const PositionSet& positions) { return (short)afterLineEnd(positions).getAcceptLexId(); };
        auto stateOf = [&](const PositionSet& positions) {
            auto iter = positions2state.find(positions);
            if (iter != positions2state.end())
                return iter->second;
            int index = (int)dfa.size();
            positions2state.emplace(positions, index);
            dfa.push_back({ positions, (short)positions.getAcceptLexId(), acceptAtEnd(positions), {} });
            return index;
        };
        // An initial state accepts nothing: no character has been read. When its positions accept a rule (a*), the state
        // reached later with the same positions does accept it: it is another state.
        auto initialStateOf = [&](const PositionSet& positions) {
            if (positions.getAcceptLexId() < 0)
                return stateOf(positions);
            dfa.push_back({ positions, -1, acceptAtEnd(positions), {} });
            return (int)dfa.size() - 1;
        };
        const bool hasAnchor = m_plainRules.size() < m_ruleCount;
        initialStateOf(firstPos);     // state 0, with all the rules
        if (hasAnchor)
        {
            PositionSet plainPos;
            for (auto* rule : m_plainRules)
                plainPos.insert(rule->getFirstPos().begin(), rule->getFirstPos().end());
            m_dfa->plainInitial = initialStateOf(plainPos);
        }
        for (size_t s = 0; s < dfa.size(); s++)
        {
            const PositionSet positions = dfa[s].positions;     // stateOf() may move dfa
            std::vector<int> next(classCount, -1);
            for (int k = 0; k < classCount; k++)
            {
                PositionSet nextPositions;
                for (auto* pos : positions)
                {
                    if (contains(pos->getValuesSet(), classStart[k]))
                        nextPositions.insert(pos->getNextPos().begin(), pos->getNextPos().end());
                }
                if (!nextPositions.empty())
                    next[k] = stateOf(nextPositions);
            }
            dfa[s].next = std::move(next);
        }
        return *m_dfa;
    }

    HiddenRules LexerContext::findHiddenRules()
    {
        HiddenRules hidden;
        std::set<int> accepted;
        // the rules that 'positions' could accept, where the rule 'idAccepted' is accepted
        auto addState = [&](const PositionSet& positions, int idAccepted) {
            if (idAccepted < 0)
                return;     // also an initial state: the empty text is no match
            accepted.insert(idAccepted);
            for (auto* pos : positions)
            {
                auto end = dynamic_cast<const EndNode*>(pos);
                if (end && end->getIdLexAccepted() != idAccepted)
                    hidden[end->getIdLexAccepted()].insert(idAccepted);
            }
        };
        for (const auto& state : determinize().states)
        {
            addState(state.positions, state.idLexAccepted);
            addState(afterLineEnd(state.positions), state.idLexAtEnd);
        }
        for (auto id : accepted)
            hidden.erase(id);
        return hidden;
    }

    void LexerContext::ComputeLexer()
    {
        if (!m_phead)
            return;			// !!! ERROR !!!

        // steps 1 and 2
        determinize();
        const auto& classStart = m_dfa->classStart;
        const auto& dfa = m_dfa->states;
        const int plainInitial = m_dfa->plainInitial;
        const int classCount = (int)classStart.size();
        auto classLast = [&](int k) { return ((k + 1 < classCount) ? classStart[k + 1] : alphabetEnd) - 1; };
        // adds class k to increasing intervals; returns false if it starts a new interval
        auto appendClass = [&](std::vector<std::pair<int, int>>& intervals, int k) {
            if (!intervals.empty() && intervals.back().second + 1 == classStart[k])
            {
                intervals.back().second = classLast(k);
                return true;
            }
            intervals.emplace_back(classStart[k], classLast(k));
            return false;
        };

        // 3 - Moore's partition refinement. A missing transition goes to the dead state, the last one. The first
        // partition groups the states by accepted lexeme, also at the end of the input: the code of a state depends only
        // on them (the trailing context given back, if any, is the one of the rule) and on its transitions.
        const int dead = (int)dfa.size();     // index of the dead state
        auto nextOf = [&](int s, int k) { return (s == dead || dfa[s].next[k] < 0) ? dead : dfa[s].next[k]; };
        std::vector<int> block(dfa.size() + 1);
        size_t blockCount = 0;
        {
            std::map<std::pair<short, short>, int> acceptBlock;
            for (int s = 0; s <= dead; s++)
            {
                auto accepted = (s == dead) ? std::pair<short, short>(-1, -1) : std::pair(dfa[s].idLexAccepted, dfa[s].idLexAtEnd);
                block[s] = acceptBlock.emplace(accepted, (int)acceptBlock.size()).first->second;
            }
            blockCount = acceptBlock.size();
        }
        while (true)
        {
            std::map<std::vector<int>, int> signatures;
            std::vector<int> newBlock(block.size());
            for (int s = 0; s <= dead; s++)
            {
                std::vector<int> signature;
                signature.reserve(classCount + 1);
                signature.push_back(block[s]);
                for (int k = 0; k < classCount; k++)
                    signature.push_back(block[nextOf(s, k)]);
                newBlock[s] = signatures.emplace(std::move(signature), (int)signatures.size()).first->second;
            }
            block = std::move(newBlock);
            if (signatures.size() == blockCount)
                break;
            blockCount = signatures.size();
        }

        // 4 - The minimal DFA: one state per block reachable from the initial states. The targets of a block are listed
        // in increasing order of their first character, with the classes leading to each.
        std::vector<int> representative(blockCount, -1);
        for (int s = 0; s < dead; s++)
        {
            if (representative[block[s]] < 0)
                representative[block[s]] = s;
        }
        std::vector<std::vector<std::pair<int, std::vector<int>>>> targets(blockCount);
        std::vector<int> order;     // breadth first from the initial states
        {
            std::vector<bool> visited(blockCount, false);
            std::queue<int> toVisit;
            for (int initial : { 0, plainInitial })
            {
                // nothing can match from the dead state: there is no state to make
                if (visited[block[initial]] || (initial != 0 && block[initial] == block[dead]))
                    continue;
                toVisit.push(block[initial]);
                visited[block[initial]] = true;
            }
            while (!toVisit.empty())
            {
                int b = toVisit.front();
                toVisit.pop();
                order.push_back(b);
                auto& blockTargets = targets[b];
                for (int k = 0; k < classCount; k++)
                {
                    int target = block[nextOf(representative[b], k)];
                    if (target == block[dead])
                        continue;
                    auto iter = std::find_if(blockTargets.begin(), blockTargets.end(), [target](const auto& pair) { return pair.first == target; });
                    if (iter == blockTargets.end())
                        blockTargets.emplace_back(target, std::vector<int>{ k });
                    else
                        iter->second.push_back(k);
                }
                for (const auto& [target, classes] : blockTargets)
                {
                    if (!visited[target])
                    {
                        visited[target] = true;
                        toVisit.push(target);
                    }
                }
            }
        }

        // The states with transitions are numbered first, in breadth first order: they are the ones in the code. The
        // final states follow.
        std::vector<State*> blockState(blockCount, nullptr);
        m_states.clear();
        for (bool withTransitions : { true, false })
        {
            for (int b : order)
            {
                if (targets[b].empty() == withTransitions)
                    continue;
                const auto& dfaState = dfa[representative[b]];
                m_states.push_back(std::make_unique<State>((short)m_states.size(), dfaState.idLexAccepted, dfaState.idLexAtEnd));
                blockState[b] = m_states.back().get();
            }
        }
        // the two initial states may be equivalent, when the rules ^r never win: then there is nothing to test
        m_testsLineStart = block[plainInitial] != block[0];
        if (m_testsLineStart)
        {
            if (auto* plainStart = blockState[block[plainInitial]])
            {
                plainStart->addReference();
                m_plainStart = plainStart;
            }
        }

        // The transitions of each state, one per target. The targets made of single characters are the cases of a
        // switch, tested first: the condition of another target may include these characters, when it makes it simpler.
        // When every character has a target, the most complex condition becomes the "else".
        for (int b : order)
        {
            const auto& blockTargets = targets[b];
            if (blockTargets.empty())
                continue;
            std::vector<int> targetOfClass(classCount, -1);    // index in blockTargets
            std::vector<std::vector<std::pair<int, int>>> targetIntervals(blockTargets.size());    // exact characters of each target
            for (size_t t = 0; t < blockTargets.size(); t++)
            {
                for (int k : blockTargets[t].second)
                {
                    targetOfClass[k] = (int)t;
                    appendClass(targetIntervals[t], k);
                }
            }
            std::vector<bool> isSwitchTarget(blockTargets.size());
            std::vector<bool> isSwitchClass(classCount, false);
            for (size_t t = 0; t < blockTargets.size(); t++)
            {
                isSwitchTarget[t] = std::all_of(targetIntervals[t].begin(), targetIntervals[t].end(), [](const auto& interval) { return interval.first == interval.second; });
                if (isSwitchTarget[t])
                    for (int k : blockTargets[t].second)
                        isSwitchClass[k] = true;
            }
            bool everyCharacter = std::find(targetOfClass.begin(), targetOfClass.end(), -1) == targetOfClass.end();

            std::vector<const Set*> sets(blockTargets.size());
            int elseTarget = -1;
            size_t elseSize = 0;
            for (size_t t = 0; t < blockTargets.size(); t++)
            {
                if (isSwitchTarget[t])
                {
                    sets[t] = makeIntervals(targetIntervals[t], m_arena);
                    continue;
                }
                // the runs of characters of the target or of the switch that contain characters of the target
                std::vector<std::pair<int, int>> intervals;
                bool runHasTarget = false;
                for (int k = 0; k < classCount; k++)
                {
                    bool isTarget = (targetOfClass[k] == (int)t);
                    if (isTarget || isSwitchClass[k])
                    {
                        if (!appendClass(intervals, k))
                        {
                            // a new run: the previous one is dropped if it has no character of the target
                            if (intervals.size() > 1 && !runHasTarget)
                                intervals.erase(intervals.end() - 2);
                            runHasTarget = false;
                        }
                        runHasTarget |= isTarget;
                    }
                }
                if (!intervals.empty() && !runHasTarget)
                    intervals.pop_back();
                sets[t] = makeSet(intervals, m_arena);
                if (everyCharacter && intervals.size() >= elseSize)
                {
                    elseTarget = (int)t;
                    elseSize = intervals.size();
                }
            }

            auto* state = blockState[b];
            for (bool switchCases : { true, false })
            {
                for (size_t t = 0; t < blockTargets.size(); t++)
                {
                    if (isSwitchTarget[t] == switchCases && (int)t != elseTarget)
                        state->addTransition(sets[t], blockState[blockTargets[t].first]);
                }
            }
            if (elseTarget >= 0)
                state->addTransition(WholeSet::get(), blockState[blockTargets[elseTarget].first]);
        }
        m_dfa.reset();
    }

    BaseLexerTreeNode *LexerContext::GetExprTree()
    {
        return m_phead;
    }

    std::string LexerContext::declareToCpp() const
    {
        std::ostringstream scode;
        int indent = 1;

        INDENT;
        scode << "void " << getMethodName() << "();" << std::endl;
        return scode.str();
    }

    std::set<const State*> LexerContext::findStatesAfterMatch(const EmissionContext& ctx) const
    {
        std::set<const State*> reached;
        std::queue<const State*> toVisit;
        for (const auto& state : getStates())
            if (ctx.canRollbackTo(state->getIdLexAccepted()))
                toVisit.push(state.get());
        while (!toVisit.empty())
        {
            const auto* state = toVisit.front();
            toVisit.pop();
            // an accepting state is another complete match, the one to go back to from there
            for (const auto& transition : state->getTransitions())
                if (transition.second->getIdLexAccepted() < 0 && reached.insert(transition.second).second)
                    toVisit.push(transition.second);
        }
        return reached;
    }

    std::string LexerContext::bodyToCpp(const std::string& onFailure, const std::map<int, std::string>& id2OnMatchCode, LargeSets& largeSets) const
    {
        std::ostringstream scode;
        int indent = 2;
        int cpt = 0;
        auto isMainContext = m_isMain;

        EmissionContext ctx{ m_isMain, m_pops, m_mapPush, m_giveBacks, id2OnMatchCode, m_testsLineStart, m_plainStart };
        ctx.withOnFailure = !onFailure.empty();
        ctx.largeSets = &largeSets;
        // a rule r/s where only r has a fixed length needs the beginning of its match: in the main context, the one of
        // the lexeme
        ctx.withMatchStart = !isMainContext && std::any_of(m_giveBacks.begin(), m_giveBacks.end(), [](const auto& pair) { return pair.second.kind == GiveBack::Kind::keep; });
        ctx.afterMatch = findStatesAfterMatch(ctx);
        // Labels of state 0 targeted by the code of a sub context: state0 after a match that does not pop (the next match
        // starts with the next character), state0_noread when the character just read does not continue the match of an
        // accepting state and starts the next match.
        if (!isMainContext)
        {
            for (const auto& state : getStates())
            {
                auto idLex = state->getIdLexAccepted();
                if ((idLex >= 0) && state->getTransitions().size() && !ctx.isPop(idLex))
                {
                    // a pushing rule gives the character back and the pushed context reads it: state0 follows the push.
                    // So does a rule r/s, and any rule when code runs at the start of the next match
                    auto givesBack = ctx.isPush(idLex) || ctx.withStartCode() || ctx.findGiveBack(idLex);
                    (state->GetId() == 0 || givesBack ? ctx.withState0 : ctx.withNoread) = true;
                }
                // a plain or pushing rule r$ at the end of the input: the next match finds nothing to read
                if ((state->getIdLexAtEnd() >= 0) && !ctx.isPop(state->getIdLexAtEnd()))
                    ctx.withState0 = true;
                for (const auto& transition : state->getTransitions())
                {
                    const auto* nextState = transition.second;
                    auto nextIdLex = nextState->getIdLexAccepted();
                    if (nextState->getTransitions().empty() && (nextIdLex >= 0) && !ctx.isPop(nextIdLex))
                        ctx.withState0 = true;
                }
            }
        }

        INDENT; scode << "bool " << getMethodName() << "(){" << std::endl; indent++;
        for (const auto& state : getStates())
        {
            if (state->getTransitions().size())
            {
                scode << state->toCpp(ctx);
                cpt++;
            }
        }
        indent--;
        if (ctx.withRollback())
        {
            // no longer match: back to the end of the last complete one, if any, and what its rule does
            INDENT; scode << "_nl_rollback:" << std::endl;
            indent++;
            INDENT; scode << "if (_nl_lastMatch >= 0) _nl_nbRead = _nl_lastEnd;" << std::endl;
            if (!isMainContext)
            {
                INDENT; scode << "_nl_c = _nl_eofValue;" << std::endl;
            }
            INDENT; scode << "switch (_nl_lastMatch){" << std::endl;
            for (const auto& state : getStates())
            {
                if (state->isRemembered(ctx))
                {
                    INDENT; scode << "case " << state->GetId() << ": goto _nl_state" << state->GetId() << "_matched;" << std::endl;
                }
            }
            INDENT; scode << "}" << std::endl;
            // in the main context, an initial state may come here at the end of the input before any character: _nl_eof tells it, and
            // fails as the main context does otherwise
            INDENT; scode << (isMainContext ? "goto _nl_eof;" : ctx.failure()) << std::endl;
            indent--;
        }
        if (isMainContext)
        {
            INDENT; scode << "_nl_eof:" << std::endl;
            indent++;
            INDENT; scode << "if (_nl_nbRead==0){" << std::endl;
            indent++;
            INDENT; scode << "_nl_lexer->_nl_accept(Lexeme::eof_);" << std::endl;
            INDENT; scode << "return true;" << std::endl;
            indent--;
            INDENT; scode << "}" << std::endl;
            if (onFailure.size())
            {
                INDENT; scode << "if (_nl_lexemeFound())" << std::endl;
                indent++;
                INDENT; scode << "return true;" << std::endl;
                indent--;
            }
            else
            {
                INDENT; scode << "return _nl_lexemeFound();" << std::endl;
            }
            indent--;
        }
        if (onFailure.size())
        {
            INDENT; scode << "_nl_fail:" << std::endl;
            indent++;
            INDENT; scode << onFailure << std::endl;
            INDENT; scode << "return false;" << std::endl;
            indent--;
        }
        INDENT; scode << "}" << std::endl << std::endl;
        return scode.str();
    }

    std::string LexerContext::getOnMatchCode()
    {
        return "";
    }

    std::string LexerContext::getDebugString() const
    {
        std::string debug;
        const std::map<int, std::string> noCode;    // the actions are not shown
        EmissionContext ctx{ m_isMain, m_pops, m_mapPush, m_giveBacks, noCode, m_testsLineStart, m_plainStart };
        // the initial state at the beginning of a line, and anywhere else
        if (m_testsLineStart)
            debug += "^->s0;else->" + (m_plainStart ? "s" + std::to_string(m_plainStart->GetId()) : std::string("fail")) + ";\n";
        for (const auto& state : getStates())
        {
            if (state->getTransitions().size())
                debug += state->toDebugString(ctx) + "\n";
        }
        return debug;
    }
}
