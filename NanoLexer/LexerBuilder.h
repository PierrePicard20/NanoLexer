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

    class LexerContext;
    // A state of the minimal DFA of a context. Its transitions are in the order of the generated code: first the ones
    // made of single characters (the cases of a switch), then the others; a transition on WholeSet is the "else" (all
    // the characters not taken by the transitions before it) and comes last. A condition may include characters of the
    // single character transitions: they are tested first. A missing character fails the match.
    class State
    {
        short       m_ident;
        std::vector<std::pair<const Set*, State*>>    m_transitions;     // set of characters, next state
        short       m_idLexAccepted;      // -1 if none
        short       m_nbRef;

        void printAction(bool isMainContext, std::ostringstream& scode, const State* nextState, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx, const std::map<int, std::string>& id2OnMatchCode, bool withOnFailure) const;
    public:
        State(short id, short acceptLex);
        State(const State&) = delete;

        inline void addTransition(const Set* set, State* next) { m_transitions.emplace_back(set, next); next->m_nbRef++; }
        std::string toDebugString(bool isMainContext, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx) const;

        inline short GetId() const { return m_ident; }
        inline short getIdLexAccepted() const { return m_idLexAccepted; }
        inline bool isReferenced() const { return m_nbRef > 0; }

        inline const std::vector<std::pair<const Set*, State*>>& getTransitions() const { return m_transitions; }

        std::string toCpp(bool isMainContext, const std::set<int>& pops, const std::map<int, LexerContext*>& pushCtx, const std::map<int, std::string>& id2OnMatchCode, bool withState0, bool withNoread, bool withOnFailure) const;
    };

    class LexerContext
    {
        Arena&                              m_arena;    // of the generator, which owns the trees and m_phead
        BaseLexerTreeNode*	                m_phead;
        std::vector<std::unique_ptr<State>> m_states;     // the minimal DFA, s0 first, in the order of their ids

        std::string	    m_name;
        bool            m_isMain;   // the main context, the one lex() starts from
        int             m_lexemeCount;
        std::set<int>   m_pops;     // only for sub contexts, contains lexeme ids
        std::map<int, LexerContext*>    m_mapPush;  // lexeme id => context to be pushed
        std::string     onMatchCode;

    public:
        LexerContext(const std::string& name, bool isMain, int lexemeCount, const std::set<int>& pops, Arena& arena);
        LexerContext(const LexerContext& ctx) = delete;
        LexerContext(LexerContext&& cts) noexcept;

        inline const std::vector<std::unique_ptr<State>>& getStates() const { return m_states; }
        inline int getLexemeCount() const { return m_lexemeCount; }
        inline const std::string& getName() const { return m_name; }
        // Name of the method of the context in the generated lexer: an internal name, with the _nl_ prefix (ADR 0002).
        inline std::string getMethodName() const { return m_isMain ? "_nl_main" : "_nl_ctx_" + m_name; }
        inline void addPushContext(int idLex, LexerContext* ctx) { m_mapPush.emplace(idLex, ctx); }

        void setExpRegList(const std::vector<BaseLexerTreeNode*>& list);

        void ComputeLexer();

        BaseLexerTreeNode *GetExprTree();
        std::string declareToCpp() const;
        std::string bodyToCpp(const std::string& onFailure, const std::map<int, std::string>& id2OnMatchCode) const;
        std::string getOnMatchCode();
        std::string getDebugString() const;
    };
}
