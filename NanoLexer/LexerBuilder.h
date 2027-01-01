// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#pragma once

#include <unordered_set>
#include <unordered_map>
#include <functional>
#include <vector>
#include <memory>
#include <sstream>

#define T_EXPRTREE	1

//#define TRACE_EXPREG
#include "LexerTreeNode.h"

namespace RegularExpression
{
    extern std::fstream		f_Unit_Lexer;

    typedef std::unordered_set<CHARSET_TYPE>   SET_CHAR;

    // True if the character c is in the set, whatever its class.
    bool contains(const Set* set, int c);

    // How a rule r/s gives its trailing context 's' back once r s is matched; for a rule r$, 's' is the '\n' (at the end of
    // the input, there is nothing to give back). Lengths are in characters, as read by
    // _nl_get(): a character may cover two positions of the input.
    struct GiveBack
    {
        enum class Kind
        {
            back,   // the last 'length' characters of the match are given back: 's' has a fixed length
            keep    // all but the first 'length' characters are given back: only 'r' has a fixed length
        };
        Kind    kind;
        int     length;

        // Nothing when neither r nor s has a fixed length.
        static std::optional<GiveBack> of(const BaseLexerTreeNode& r, const BaseLexerTreeNode& s);

        // " back N" or " keep N"
        std::string toDebugString() const;
        // Statements moving a generated lexer state from the end of the match to the end of r. 'state' is the prefix of
        // its members (empty for the current state), 'matchStart' the position of the beginning of the match.
        std::string toCpp(const std::string& state, const std::string& matchStart) const;
    };
    typedef std::map<int, GiveBack> GiveBacks;   // by lexeme id, for the rules r/s and r$ of a context

    // A set of more intervals than this is a large set (ADR 0006). At this size, the inline condition is about as long as
    // a call to the search plus the table.
    constexpr size_t largeSetThreshold = 8;

    // The large sets of a generated lexer, gathered over all its contexts as their code is emitted. Each distinct list of
    // intervals is one table of the lexer, shared by every transition on it: on the set (a MultiInterval) and on its
    // complement (a MultiAntiInterval excluding these intervals).
    class LargeSets
    {
        std::map<std::vector<std::pair<int, int>>, int>   m_ids;        // intervals => table number
        std::vector<const std::vector<std::pair<int, int>>*> m_tables;  // the intervals of each table, by number
    public:
        // The condition testing that varName is in the set, through its table; empty if the set is not large.
        std::string condition(const Set* set, const std::string& varName);
        // The members of the generated lexer: the tables and the search. Empty without a large set.
        std::string toCpp() const;
    };

    class LexerContext;
    class State;
    // What the code and the debug string of a state need to know about its context.
    struct EmissionContext
    {
        bool                                    isMainContext;
        const std::set<int>&                    pops;               // lexeme ids of the pop rules
        const std::map<int, LexerContext*>&     pushCtx;            // lexeme id => context to be pushed
        const GiveBacks&                        giveBacks;
        const std::map<int, std::string>&       id2OnMatchCode;
        // With rules ^r, a match starts in s0 at the beginning of a line, and in 'plainStart' (null if no rule can match
        // there) anywhere else
        bool                                    testsLineStart;
        const State*                            plainStart;
        // for the generated code only
        bool    withOnFailure = false;      // the context has a failure action, at _nl_fail
        bool    withState0 = false;         // a match ends with a goto _nl_state0
        bool    withNoread = false;         // a match ends with a goto _nl_state0_noread
        bool    withMatchStart = false;     // _nl_matchStart is needed
        // Rollback to the last complete match: the states accepting no rule that a match may reach after a complete one,
        // without another one in between. They fail with a goto _nl_rollback, back to the last state that isRemembered().
        // In the main context, only the matches of pushing rules count: lex() goes back to the accept of a plain rule
        std::set<const State*>  afterMatch;
        LargeSets*  largeSets = nullptr;    // the tables of the lexer's large sets; null: every set is tested inline

        // Code runs at _nl_state0, before the first character of a match. A match can then only start there: never with a
        // character already read (_nl_state0_noread), and a transition to s0 goes to _nl_state0_continue
        inline bool withStartCode() const { return withMatchStart || testsLineStart || withRollback(); }
        inline bool withRollback() const { return !afterMatch.empty(); }
        // The statement leaving a pushed context that fails
        inline const char* failure() const { return withOnFailure ? "goto _nl_fail;" : "return false;"; }
        inline bool isPop(int idLex) const { return pops.find(idLex) != pops.end(); }
        inline bool isPush(int idLex) const { return pushCtx.find(idLex) != pushCtx.end(); }
        // True if _nl_rollback goes back to a match of the rule (-1: none): any rule in a pushed context, a pushing rule in
        // the main one
        inline bool canRollbackTo(int idLex) const { return idLex >= 0 && (!isMainContext || isPush(idLex)); }
        // The action of the rule, empty if none (-1: no rule)
        inline std::string findAction(int idLex) const
        {
            auto iter = id2OnMatchCode.find(idLex);
            return (iter != id2OnMatchCode.end()) ? iter->second : std::string();
        }
        // null when the rule has no trailing context
        inline const GiveBack* findGiveBack(int idLex) const
        {
            auto iter = giveBacks.find(idLex);
            return (iter != giveBacks.end()) ? &iter->second : nullptr;
        }
    };

    // A state of the minimal DFA of a context. Its transitions are in the order of the generated code: first the ones
    // made of single characters (the cases of a switch), then the others; a transition on WholeSet is the "else" (all
    // the characters not taken by the transitions before it) and comes last. A condition may include characters of the
    // single character transitions: they are tested first. A missing character fails the match.
    class State
    {
        short       m_ident;
        std::vector<std::pair<const Set*, State*>>    m_transitions;     // set of characters, next state
        short       m_idLexAccepted;      // -1 if none
        short       m_idLexAtEnd;         // rule r$ accepted if the input ends here, -1 if none. It wins over m_idLexAccepted: the line end makes a longer match
        short       m_nbRef;

        // What runs once the rule idLex is matched. With afterCondition, the code follows an "if (...)": it must be a
        // single statement. With atEnd, the match ended with the input: no character is given back.
        void printAction(const EmissionContext& ctx, std::ostringstream& scode, int idLex, bool afterCondition, bool atEnd = false) const;
    public:
        State(short id, short acceptLex, short acceptLexAtEnd);
        State(const State&) = delete;

        inline void addTransition(const Set* set, State* next) { m_transitions.emplace_back(set, next); next->m_nbRef++; }
        // the state is targeted by something else than a transition
        inline void addReference() { m_nbRef++; }
        std::string toDebugString(const EmissionContext& ctx) const;

        inline short GetId() const { return m_ident; }
        inline short getIdLexAccepted() const { return m_idLexAccepted; }
        inline short getIdLexAtEnd() const { return m_idLexAtEnd; }
        inline bool isReferenced() const { return m_nbRef > 0; }

        inline const std::vector<std::pair<const Set*, State*>>& getTransitions() const { return m_transitions; }

        // True if the match of this accepting state is remembered, for _nl_rollback to go back to it: a transition leads
        // to a state that accepts no rule, where the match may fail.
        bool isRemembered(const EmissionContext& ctx) const;

        std::string toCpp(const EmissionContext& ctx) const;
    };

    // The rules of a context that are never accepted, though they match some text (see GLOSSARY.md: Hidden rule): the id of
    // each one => the ids of the rules accepted in its place, all before it.
    typedef std::map<int, std::set<int>> HiddenRules;

    class LexerContext
    {
        // The automaton given by the followpos construction, before its minimization: one state per set of positions.
        struct Dfa
        {
            struct State
            {
                PositionSet         positions;
                short               idLexAccepted;
                short               idLexAtEnd;     // rule r$ accepted at the end of the input (-1: none)
                std::vector<int>    next;           // the transition on each class (-1: none)
            };
            std::vector<int>    classStart;         // alphabet class k is [classStart[k], classStart[k+1]-1]
            std::vector<State>  states;             // the initial state with all the rules first
            int                 plainInitial = 0;   // the initial state with the rules without '^'
        };

        Arena&                              m_arena;    // of the generator, which owns the trees and m_phead
        BaseLexerTreeNode*	                m_phead;
        std::vector<BaseLexerTreeNode*>     m_plainRules;   // the trees of the rules without the anchor '^'
        size_t                              m_ruleCount = 0;    // the rules in the automaton: not the keywords of a table
        std::unique_ptr<Dfa>                m_dfa;      // built by determinize(), until ComputeLexer() has minimized it
        std::vector<std::unique_ptr<State>> m_states;     // the minimal DFA, s0 first, in the order of their ids
        bool            m_testsLineStart = false;   // the rules ^r make a difference: a match has two possible initial states
        const State*    m_plainStart = nullptr;     // then, the one out of the beginning of a line; null if nothing can match there

        std::string	    m_name;
        bool            m_isMain;   // the main context, the one lex() starts from
        int             m_lexemeCount;
        std::set<int>   m_pops;     // only for sub contexts, contains lexeme ids
        std::map<int, LexerContext*>    m_mapPush;  // lexeme id => context to be pushed
        GiveBacks       m_giveBacks;    // how the rules r/s give s back. One per rule, so the accepted lexeme of a state is enough to know it
        std::string     onMatchCode;

        // The automaton of the rules, built once for each list of rules.
        const Dfa& determinize();
        // See EmissionContext::afterMatch
        std::set<const State*> findStatesAfterMatch(const EmissionContext& ctx) const;

    public:
        LexerContext(const std::string& name, bool isMain, int lexemeCount, const std::set<int>& pops, const GiveBacks& giveBacks, Arena& arena);
        LexerContext(const LexerContext& ctx) = delete;
        LexerContext(LexerContext&& cts) noexcept;

        inline const std::vector<std::unique_ptr<State>>& getStates() const { return m_states; }
        inline int getLexemeCount() const { return m_lexemeCount; }
        inline const std::string& getName() const { return m_name; }
        // Name of the method of the context in the generated lexer: an internal name, with the _nl_ prefix (ADR 0002).
        inline std::string getMethodName() const { return m_isMain ? "_nl_main" : "_nl_ctx_" + m_name; }
        inline void addPushContext(int idLex, LexerContext* ctx) { m_mapPush.emplace(idLex, ctx); }

        // 'plainRules' are the trees of 'list' whose rule has no anchor '^'
        void setExpRegList(const std::vector<BaseLexerTreeNode*>& list, const std::vector<BaseLexerTreeNode*>& plainRules);

        // The rules of setExpRegList() that no state of their automaton accepts, the end of the input (r$) and both initial
        // states (^r) included. Exact: removing them gives the same minimal automaton.
        HiddenRules findHiddenRules();

        void ComputeLexer();

        BaseLexerTreeNode *GetExprTree();
        std::string declareToCpp() const;
        // The method of the context. Its large sets are added to 'largeSets', shared by the contexts of the lexer.
        std::string bodyToCpp(const std::string& onFailure, const std::map<int, std::string>& id2OnMatchCode, LargeSets& largeSets) const;
        std::string getOnMatchCode();
        std::string getDebugString() const;
    };
}
