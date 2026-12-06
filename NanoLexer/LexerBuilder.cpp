#pragma warning(disable:4503)

#include <string>
#include <fstream>
#include <memory.h>
#include <stdio.h>
#include <cassert>

#include "LexerBuilder.h"

#ifdef TRACE_EXPREG
std::fstream	trace_expreg;
#endif

#define INDENT		for (int z=0;z<indent;z++) {scode << "    ";}

namespace std
{
    bool less<::RegularExpression::State>::operator()(const ::RegularExpression::State &lhs, const ::RegularExpression::State &rhs) const
    {
        return lhs.GetId() < rhs.GetId();
    }
}

namespace RegularExpression
{
    //////////////////////////////////////////////////////////////////////////
    //  State

    State::State(const PositionSet &a, short id, short acceptLex, Arena& arena)
        :m_positions(a), m_arena(&arena)
    {
        m_ident = id;
        m_idLexAccepted = acceptLex;
        m_nbRef = 0;
    }

    State::State(State&& s) noexcept
        :m_positions(std::move(s.m_positions))
        ,m_transitions(std::move(s.m_transitions))
        ,m_arena(s.m_arena)
    {
        m_ident = s.m_ident;
        m_idLexAccepted = s.m_idLexAccepted;
        m_nbRef = s.m_nbRef;
    }

    bool State::operator==(const State & s) const
    {
        if (m_idLexAccepted != s.m_idLexAccepted)
            return false;
        if (m_transitions.size() != s.m_transitions.size())
            return false;
        auto iter1 = m_transitions.begin();
        auto iter2 = s.m_transitions.begin();
        for (;iter1 != m_transitions.end();iter1++,iter2++)
        {
            if (iter1->first.intersectAll(*m_arena) != iter2->first.intersectAll(*m_arena))
                return false;
            if (iter1->second != iter2->second)
                return false;
        }
        return true;
    }

    void    State::ComputeNextStates(std::map<PositionSet, State>&   mapState, std::vector<State*>&   listState)
    {
        auto expressions = m_positions.BreakByPositionSet(*m_arena);
        for (const auto& pair : expressions)
        {
            auto& positionSet = pair.first;
            PositionSet next;
            for (auto pos : positionSet)
            {
                auto temp = pos->getNextPos();
                next.insert(temp.begin(), temp.end());
            }

            if (next.size() == 0)
                continue;

            State *newState = nullptr;
            auto iter = mapState.find(next);
            if (iter == mapState.end())
            {
                int nextId = (int)mapState.size();
                auto iter = mapState.emplace(next, State(next,nextId,next.getAcceptLexId(),*m_arena));
                assert(iter.second);
                newState = &iter.first->second;
                listState.push_back(newState);
            }
            else
                newState = &iter->second;

            // if it's not a duplicate transition ... 
            bool alreadyExist = false;
            for (auto& transition : m_transitions)
            {
                auto exprDisplay = transition.first;
                auto state = transition.second;
                if (state == newState && exprDisplay == pair.second)
                {
                    alreadyExist = true;
                    break;
                }
            }
            if (!alreadyExist)
                // ... we save the new transition
                m_transitions.emplace_back(pair.second, newState);
        }
    }

    bool State::removeRedundantTransitions()
    {
        bool changed = false;
        for (auto iter = m_transitions.begin(); iter != m_transitions.end();)
        {
            const auto& expr1 = iter->first;
            const State* state1 = iter->second;
            auto next = iter;
            next++;
            bool toRemove = false;
            for (; next != m_transitions.end(); next++)
            {
                const auto& expr2 = next->first;
                const State* state2 = next->second;
                if (state1 == state2)
                {
                    if (expr1.intersectAll(*m_arena)->substract(expr2.intersectAll(*m_arena), *m_arena) == EmptySet::get())
                    {
                        toRemove = true;
                        changed = true;
                        break;
                    }
                }
            }
            if (toRemove)
                iter = m_transitions.erase(iter);
            else
                iter++;
        }
        return changed;
    }

    bool State::replace(const State * oldState, State * newState)
    {
        bool changed = false;
        for (auto& transition : m_transitions)
        {
            if (transition.second == oldState)
            {
                transition.second = newState;
                changed = true;
            }
        }
        return changed;
    }

    std::string State::toDebugString(bool isMainContext, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx) const
    {
        // "push <Context>" for a pushing rule, followed in the main context by the rule accepted once the push succeeds
        auto pushStr = [&](int idLex) {
            std::string str = "push " + pushCtx.find(idLex)->second->getName();
            if (isMainContext)
                str += " accept " + std::to_string(idLex);
            return str;
        };
        auto isPush = [&](int idLex) { return pushCtx.find(idLex) != pushCtx.end(); };
        std::string debug = "s";
        debug += std::to_string(GetId());
        debug += ":";
        for (const auto& pair : getTransitions())
        {
            auto exprNode = pair.first;
            auto *nextState = pair.second;
            auto exprStr = exprNode.toDebugString();
            debug += exprStr.size()?exprStr:"else";
            if (nextState->getTransitions().size())
            {
                debug += "->s";
                debug += std::to_string(nextState->GetId());
            }
            else if (isPush(nextState->getIdLexAccepted()))
            {
                debug += "->" + pushStr(nextState->getIdLexAccepted());
            }
            else if (pops.find(nextState->getIdLexAccepted()) != pops.end())
            {
                debug += "->pop";
            }
            else if (!isMainContext)
            {
                // a plain rule of a pushed context goes back to the start state of its context
                debug += "->s0";
            }
            else if (nextState->getIdLexAccepted()>=0)
            {
                debug += "->accept ";
                debug += std::to_string(nextState->getIdLexAccepted());
            }
            else
            {
                assert(false);
            }
            debug += ";";
        }
        if (getIdLexAccepted() >= 0)
        {
            if (isPush(getIdLexAccepted()))
            {
                debug += "else->" + pushStr(getIdLexAccepted());
            }
            else if (pops.find(getIdLexAccepted()) == pops.end())
            {
                if (!isMainContext)
                {
                    debug += "else->s0";
                }
                else
                {
                    debug += "else->accept ";
                    debug += std::to_string(getIdLexAccepted());
                }
            }
            else
                debug += "else->pop";
            debug += ";";
        }
#ifdef TRACE_EXPREG
        debug += "    ";
        debug += m_positions.toDebugIdList();
#endif
        return debug;
    }

    void State::printAction(bool isMainContext, std::ostringstream& scode, const State* nextState, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx, const std::map<int, std::string>& id2OnMatchCode, bool withOnFailure) const
    {
        auto iterCtx = pushCtx.find(nextState->getIdLexAccepted());
        auto mustPush = iterCtx != pushCtx.end();
        auto mustReturn = (pops.find(nextState->getIdLexAccepted()) != pops.end());
        auto iterOnMatch = id2OnMatchCode.find(nextState->getIdLexAccepted());
        std::string onMatch = (iterOnMatch != id2OnMatchCode.end()) ? iterOnMatch->second : "";
        // a rule either pushes or pops (one action per expression): a pushing rule never returns from its context
        if (mustPush)
        {
            if (isMainContext)
            {
                scode << "if (" << iterCtx->second->getName() << "()){ lexer->accept((Lexeme)" << nextState->getIdLexAccepted() << "); return true;}else";
                if (withOnFailure)
                    scode << "{if (lexemeFound()) return true; goto fail;}";
                else
                    scode << " return lexemeFound();";
            }
            else
            {
                // the action of the pushing rule runs only once the pushed context has returned successfully
                if (onMatch.empty())
                    scode << "if (" << iterCtx->second->getName() << "()) goto state0; else " << (withOnFailure ? " goto fail;" : " return false;");
                else
                    scode << "if (" << iterCtx->second->getName() << "()){" << onMatch << "goto state0;} else " << (withOnFailure ? " goto fail;" : " return false;");
            }
        }
        else if (isMainContext)
        {
            scode << "lexer->accept((Lexeme)" << nextState->getIdLexAccepted() << ");" << " return true;";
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
                scode << "goto state0;";
            else
                scode << "{" << onMatch << "goto state0;}";
        }
    }

    bool State::IsRecursiveState() const
    {
        for (const auto& transition : getTransitions())
        {
            const auto* nextState = transition.second;
            if (nextState == this)
                return true;
        }
        return false;
    }

    std::string State::toCpp(bool isMainContext, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx, const std::map<int, std::string>& id2OnMatchCode, bool withState0, bool withNoread, bool withOnFailure) const
    {
        std::ostringstream scode;
        int indent = 2;
        int singleCharCount = 0;
        int otherSetCount = 0;

        if (isReferenced())
        {
            INDENT; scode << "state" << GetId() << ":" << std::endl;
        }
        indent++;
        // a pushing rule is accepted only once its pushed context has returned successfully: its tentative match is not
        // an accept point
        if ((getIdLexAccepted() >= 0) && isMainContext && (pushCtx.find(getIdLexAccepted()) == pushCtx.end()))
        {
            INDENT; scode << "lexer->accept((Lexeme)" << getIdLexAccepted() << ");" << std::endl;
        }
        if ((IsRecursiveState() || withState0) && (GetId() == 0))
        {
            INDENT; scode << "int c;" << std::endl;
            indent--;
            INDENT; scode << "state0:" << std::endl;
            indent++;
            INDENT;
        }
        else
        {
            INDENT; if (GetId() == 0) scode << "int ";
        }
        if (isMainContext)
        {
            scode << "c = get(); if (c==Traits::eof()) goto eof;" << std::endl;
        }
        else
        {
            scode << "c = get(); if (c==Traits::eof())" << (withOnFailure?" goto fail;":" return false;") << std::endl;
        }
        if ((GetId() == 0) && !isMainContext && withNoread)
        {
            indent--;
            INDENT; scode << "state0_noread:" << std::endl; indent++;
        }
        for (const auto& transition : getTransitions())
        {
            const auto& expr = transition.first;
            const auto* nextState = transition.second;
            if (expr.hasOnlySingleChar(*m_arena))
            {
                if (singleCharCount == 0)
                {
                    INDENT;
                    scode << "switch (c){" << std::endl;
                }
                auto set = expr.intersectAll(*m_arena);
                auto inter = dynamic_cast<const Interval*>(set);
                const Interval *interval = nullptr;
                if (!inter)
                {
                    auto multiInterval = dynamic_cast<const MultiInterval*>(set);
                    interval = &*multiInterval->getIntervals().begin();
                    if (!interval)
                        assert(false);
                }
                else
                {
                    interval = inter;
                }
                INDENT;
                scode << "case " << char2stringExpr(interval->getMin()) << ": ";
                if (nextState->getTransitions().size())
                    scode << "goto state" << nextState->GetId() << ";" << std::endl;
                else if (nextState->getIdLexAccepted() >= 0)
                {
                    printAction(isMainContext, scode, nextState, pops, pushCtx, id2OnMatchCode, withOnFailure);
                    scode << std::endl;
                }
                else
                    assert(false);
                singleCharCount++;
            }
            else
            {
                if (otherSetCount == 0 && singleCharCount)
                {
                    INDENT; scode << "default:" << std::endl;
                }
                INDENT;
                if (expr.size())
                {
                    // then it's an "else"
                    scode << "if (";
                    int cpt = 0;
                    bool withParenthesis = expr.size() > 1;
                    for (auto *val : expr)
                    {
                        if (cpt)
                            scode << "||";
                        if (withParenthesis)
                            scode << "(";
                        auto condition = val->toCpp("c", false);
                        if (condition.length() == 0)
                            assert(false);
                        scode << condition;
                        if (withParenthesis)
                            scode << ")";
                        cpt++;
                    }
                    scode << ") ";
                }
                if (nextState->getTransitions().size())
                {
                    scode << "goto state" << nextState->GetId() << ";" << std::endl;
                }
                else if (nextState->getIdLexAccepted() >= 0)
                {
                    printAction(isMainContext, scode, nextState, pops, pushCtx, id2OnMatchCode, withOnFailure);
                    scode << std::endl;
                }
                else
                {
                    assert(false);
                }
                otherSetCount++;
            }
        }
        if (singleCharCount)
        {
            INDENT; scode << "}" << std::endl;    // closes the switch
        }
        if ((getIdLexAccepted() >= 0) && (pushCtx.find(getIdLexAccepted()) != pushCtx.end()))
        {
            // c is not part of the match: it is given back to the pushed context
            INDENT; scode << "nbRead--; ";
            printAction(isMainContext, scode, this, pops, pushCtx, id2OnMatchCode, withOnFailure);
            scode << std::endl;
        }
        else if (getIdLexAccepted() >= 0)
        {
            auto mustReturn = (pops.find(getIdLexAccepted()) != pops.end())||isMainContext;
            auto iterOnMatch = id2OnMatchCode.find(getIdLexAccepted());
            std::string onMatch = (!isMainContext && (iterOnMatch != id2OnMatchCode.end())) ? iterOnMatch->second : "";
            if (mustReturn)
            {
                if (onMatch.empty())
                {
                    INDENT; scode << "return true;" << std::endl;
                }
                else
                {
                    INDENT; scode << "{" << onMatch << "return true;}" << std::endl;
                }
            }
            else
            {
                if (onMatch.empty())
                {
                    INDENT; scode << "goto " << ((GetId() == 0) ? "state0;" : "state0_noread;") << std::endl;
                }
                else
                {
                    INDENT; scode << "{" << onMatch <<  "goto " << ((GetId() == 0) ? "state0;" : "state0_noread;") << "}" << std::endl;
                }
            }
        }
        else if (!isMainContext)
        {
            INDENT; scode << (withOnFailure ? "goto fail;" : "return false;") << std::endl;
        }
        else
        {
            if (withOnFailure)
            {
                INDENT; scode << "if (lexemeFound()) return true; goto fail;" << std::endl;
            }
            else
            {
                INDENT; scode << "return lexemeFound();" << std::endl;
            }
        }
        return scode.str();
    }

    //////////////////////////////////////////////////////////////////////////

    LexerContext::LexerContext(const std::string& name, bool isMain, int lexemeCount, const std::set<int>& pops, Arena& arena)
        :m_arena(arena), m_isMain(isMain), m_pops(pops)
    {
        m_phead = nullptr;
        m_name = name;
        m_lexemeCount = lexemeCount;
    }

    LexerContext::LexerContext(LexerContext&& ctx) noexcept
        :m_arena(ctx.m_arena)
    {
        m_phead = ctx.m_phead; ctx.m_phead = nullptr;
        m_mapState = std::move(ctx.m_mapState);
        m_states = std::move(ctx.m_states);
        m_AcceptState = std::move(ctx.m_AcceptState);
        m_name = std::move(ctx.m_name);
        m_isMain = ctx.m_isMain;
        m_lexemeCount = ctx.m_lexemeCount; ctx.m_lexemeCount = 0;
        m_pops = std::move(ctx.m_pops);
        m_mapPush = std::move(ctx.m_mapPush);
    }

    void LexerContext::setExpRegList(const std::vector<BaseLexerTreeNode*>& list)
    {
        m_phead = m_arena.make<OrNode>(m_arena, list);
    }

    void LexerContext::ComputeLexer()
    {
        std::vector<State*>   listState;
        std::map<int, short>  pos2acceptLex;

        if (!m_phead)
            return;			// !!! ERROR !!!

#ifdef TRACE_EXPREG
        std::ofstream   traceFile;
        traceFile.open("c:\\temp\\exp_reg_tree.txt", std::ios::app);
        m_phead->trace(traceFile, 0);
        traceFile.close();
#endif

        m_phead->computeFirstPos();
        m_phead->computeLastPos();
        const auto &FirstPos = m_phead->getFirstPos();
        const auto &LastPos = m_phead->getLastPos();
        m_phead->computeNextPos();

        auto iterState = m_mapState.emplace(FirstPos, State(FirstPos,0,-1,m_arena));
        assert(iterState.second);   // check that starting state was added
        auto &initialState = iterState.first->second;
        listState.push_back(&initialState);
        do
        {
            std::vector<State*>   newStates;
            for (auto *state : listState)
            {
                state->ComputeNextStates(m_mapState, newStates);
                m_states.push_back(state);
            }
            listState = std::move(newStates);
        } while (listState.size());

        // simplify when possible
        bool changed = false;
        do
        {
            changed = false;

            // remove redundant transitions
            for (auto *state : m_states)
                changed |= state->removeRedundantTransitions();

            // look for duplicate states
            std::map<State*, State*> statesToBeRemoved;
            for (auto iter1 = m_states.begin();iter1!=m_states.end();)
            {
                if (iter1 != m_states.end() && statesToBeRemoved.find(*iter1) != statesToBeRemoved.end())
                    iter1++;
                if (iter1 == m_states.end())
                    break;
                auto *state1 = *iter1;
                iter1++;
                for (auto iter2 = iter1; iter2 != m_states.end();iter2++)
                {
                    auto *state2 = *iter2;
                    if (state1 != state2 && *state1 == *state2)
                        statesToBeRemoved.emplace(state2, state1);
                }
            }

            // replace everywhere reference to state2 by a reference to state1
            for (auto& pair : statesToBeRemoved)
            {
                State *oldState = pair.first;
                State *newState = pair.second;
                for (auto iter = m_states.begin(); iter != m_states.end();)
                {
                    State *state = *iter;
                    if (state == oldState)
                    {
                        iter = m_states.erase(iter);
                    }
                    else
                    {
                        changed |= state->replace(oldState, newState);
                        iter++;
                    }
                }
            }
        } while (changed);

        // count the references on each state
        for (auto *state : m_states)
        {
            for (const auto &pair : state->getTransitions())
            {
                auto *s = pair.second;
                s->incrRefCount();
            }
        }
    }

    BaseLexerTreeNode *LexerContext::GetExprTree()
    {
        return m_phead;
    }

    const std::map<PositionSet, State>& LexerContext::getMapState() const
    {
        return m_mapState;
    }

    std::string LexerContext::declareToCpp() const
    {
        std::ostringstream scode;
        int indent = 1;

        INDENT;
        scode << "void " << m_name << "();" << std::endl;
        return scode.str();
    }

    std::string LexerContext::bodyToCpp(const std::string& onFailure, const std::map<int, std::string>& id2OnMatchCode) const
    {
        std::ostringstream scode;
        int indent = 2;
        int cpt = 0;
        auto isMainContext = m_isMain;

        // Labels of state 0 targeted by the code of a sub context: state0 after a match that does not pop (the next match
        // starts with the next character), state0_noread when the character just read does not continue the match of an
        // accepting state and starts the next match.
        bool withState0 = false;
        bool withNoread = false;
        if (!isMainContext)
        {
            for (const auto* state : getStates())
            {
                auto idLex = state->getIdLexAccepted();
                if ((idLex >= 0) && state->getTransitions().size() && (m_pops.find(idLex) == m_pops.end()))
                {
                    // a pushing rule gives the character back and the pushed context reads it: state0 follows the push
                    auto isPush = (m_mapPush.find(idLex) != m_mapPush.end());
                    (state->GetId() == 0 || isPush ? withState0 : withNoread) = true;
                }
                for (const auto& transition : state->getTransitions())
                {
                    const auto* nextState = transition.second;
                    auto nextIdLex = nextState->getIdLexAccepted();
                    if (nextState->getTransitions().empty() && (nextIdLex >= 0) && (m_pops.find(nextIdLex) == m_pops.end()))
                        withState0 = true;
                }
            }
        }

        INDENT; scode << "bool " << m_name << "(){" << std::endl; indent++;
        for (auto* state : getStates())
        {
            if (state->getTransitions().size())
            {
                scode << state->toCpp(m_isMain, m_pops, m_mapPush, id2OnMatchCode, withState0, withNoread, onFailure.size()>0);
                cpt++;
            }
        }
        indent--;
        if (isMainContext)
        {
            INDENT; scode << "eof:" << std::endl;
            indent++;
            INDENT; scode << "if (nbRead==0){" << std::endl;
            indent++;
            INDENT; scode << "lexer->accept(Lexeme::eof_);" << std::endl;
            INDENT; scode << "return true;" << std::endl;
            indent--;
            INDENT; scode << "}" << std::endl;
            if (onFailure.size())
            {
                INDENT; scode << "if (lexemeFound())" << std::endl;
                indent++;
                INDENT; scode << "return true;" << std::endl;
                indent--;
            }
            else
            {
                INDENT; scode << "return lexemeFound();" << std::endl;
            }
            indent--;
        }
        if (onFailure.size())
        {
            INDENT; scode << "fail:" << std::endl;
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
        for (auto state : getStates())
        {
            if (state->getTransitions().size())
                debug += state->toDebugString(m_isMain, m_pops, m_mapPush) + "\n";
        }
        return debug;
    }
}
