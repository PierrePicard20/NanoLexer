// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
#include <string>
#include <vector>
#include <tuple>
#include <memory>
#include <map>
#include <set>

namespace RegularExpression
{
	class BaseLexerTreeNode;
	class Arena;
	struct GiveBack;
}

namespace NanoLexer
{
	// class LexerGenerator allows to define the model of a lexer.
	// The generated lexers may contain several contexts, which allows a higher power of expression. 
	// This feature is required to match C multiline comments and strings.
	class LexerGenerator
	{
	public:
		enum class ActionOnMatch
		{
			none		// no specific action
			, pop		// pop the current context
			, push		// push a new context
		};

		// How the generated lexer goes on after unknown text in the main context (text matching no expression).
		enum class UnknownRecovery
		{
			SkipAttempt		// default: everything the failed attempt read is one unknown lexeme, the effects of the
							// actions run meanwhile are kept
			, SkipOneChar	// the unknown lexeme is one character, the lexer state is restored and lexing restarts at
							// the next character
		};

		// class Expression contains all information related to a regular expression and for its parsing
		class Expression
		{
		public:
			// Set the context that must be pushed when a match of the current regular expression is found.
			// The 'name' must be a name of a context defined at some point my the method LexerGenerator::newContext().
			Expression* setPushContext(const std::string& name);

			// Set an action Pop.
			Expression* setPopAction();

			// Add statements in the generated lexer that will be called when a match if found for the expression.
			// Overrides LexerGenerator::addDefaultMainContextOnMatch() for the present expression, even when 'code' is empty.
			// In the main context, the code may return a value from lex(); otherwise the lexeme is ignored and lex()
			// moves on to the next one.
			Expression* addOnMatchCode(const std::string& code);

			// Getters
			inline const std::string& getName() const { return name; }
			inline const std::string& getExpression() const { return expr; }
			inline ActionOnMatch getAction() const { return action; }
			inline const std::string& getPushedContext() const { return pushedContext; }
			inline bool hasOnMatchCode() const { return hasMatchCode; }
			inline const std::string& getOnMatchCode() const { return matchCode; }
		private:
			friend LexerGenerator;

			Expression(const std::string& name, const std::string& expr, LexerGenerator& lg);

			LexerGenerator& lexerGenerator;
			std::string name;
			std::string expr;
			std::string matchCode;
			bool hasMatchCode;	// set by addOnMatchCode(), even with an empty code
			ActionOnMatch	action;	// default is none
			std::string		pushedContext;	// valid only when action==ActionOnMatch::push
			RegularExpression::BaseLexerTreeNode*	tree = nullptr;	// parsed 'expr', in the generator's arena; incomplete after a syntax error
			RegularExpression::BaseLexerTreeNode*	caseInsensitiveTree = nullptr;	// of a macro: 'expr' parsed as in a group (?i:...); null for a rule
			RegularExpression::BaseLexerTreeNode*	trailingTree = nullptr;	// of a rule r/s: its 's', 'tree' being its 'r'; of a rule r$: the line end; else null
			const RegularExpression::GiveBack*	giveBack = nullptr;	// how 's' is given back, in the arena; set with 'trailingTree'
			bool	atLineStart = false;	// rule ^r, 'tree' being its 'r'
		};

		LexerGenerator(const std::string& name, bool throwEarly=false);
		~LexerGenerator();
		// the trees of the rules and macros point into the generator's arena and the rules refer to their generator
		LexerGenerator(const LexerGenerator&) = delete;
		LexerGenerator& operator=(const LexerGenerator&) = delete;

		// Create a new expression associated with the current context. 'name' is the lexeme name (Lexeme enum element
		// 'name_'); when empty, an expression made only of letters is its own name ("if" gives 'if_'), "(?i:letters)" is
		// named after its letters as written ("(?i:Select)" gives 'Select_'), any other gets '_lexeme_N', N counting the
		// expressions added so far. A name is unique within a context.
		// "(?i:r)" matches 'r' without regard to case: each character and interval of 'r' also matches the characters with
		// the same simple case folding (an ASCII and a non-ASCII character are never equivalent); the predefined classes
		// and \p{...} are unchanged.
		// "r/s" matches 'r' only when it is followed by 's', which is not part of the lexeme and is read again by the
		// next match ('\/', "/" between quotes or '/' inside brackets is an ordinary character).
		// "r$" matches 'r' only at the end of a line or of the input ('$' is an ordinary character when it is not the last
		// one of the expression).
		// "^r" matches 'r' only at the beginning of a line or of the input ('\^', "^" between quotes or a verbatim
		// expression is an ordinary character; elsewhere in an expression, an unescaped '^' is an error).
		Expression* addExpression(const std::string& expr, const std::string& name="");

		// Name generated for an unnamed expression whose name does not depend on its position: the letters of an
		// expression made only of letters, or of a case-insensitive group of letters only, "(?i:letters)"; else empty (the
		// expression gets '_lexeme_N').
		static std::string lettersOnlyName(const std::string& expr);
		// True for the names of the predefined lexemes ('eof', 'unknown'), already elements of the Lexeme enum.
		static bool isPredefinedLexemeName(const std::string& name);
		// True for a name of the form of the '_lexeme_N' generated names.
		static bool isPositionalName(const std::string& name);

		// Create a new expression associated with the current context, that matches exactly the text 'expr', whatever it
		// contains: no character is special, not even '\', '"', '{' or '$' (useful for example for operators).
		Expression* addVerbatimExpression(const std::string& expr, const std::string& name="");

		Expression* getExpression(const std::string& name);

		// Create a new macro that can be used in expressions (with the macro's name surrounded by curly brakets).
		// Macros are not associated with a specific context.
		Expression* addMacro(const std::string& expr, const std::string& name);

		Expression* getMacro(const std::string& name);

		// Declare a lexeme without rule: the Lexeme enum element 'name_', after the lexemes of the rules, in order of
		// declaration. It has no state and changes neither the automaton nor the ids of the rules; a main-context action
		// reports it with accept(Lexeme::name_). As a macro, it belongs to no context. 'name' must be an identifier, not
		// 'eof' nor 'unknown', not starting with '_lexeme_' (reserved for generated names), declared once, and not the name of a main-context rule
		// (checked by generateLexer()).
		void declareLexeme(const std::string& name);

		// The declared lexemes, in order of declaration.
		inline const std::vector<std::string>& getDeclaredLexemes() const { return declaredLexemes; }

		// Close the current context and open a new one.
		void newContext(const std::string& name);

		// Keyword tables (off by default): a main-context rule matching a single text of printable ASCII, also matched by
		// a rule after it (its host rule, typically 'if' and an identifier rule), is recognized by looking the match of
		// the host rule up in a table instead of by states of its own. The lexer is the same, only smaller: same lexemes,
		// and the keyword's action (or the default action) runs, not the host's. A rule is folded only when no rule before
		// it matches its text, and neither it nor its host rule has a push, a trailing context or an anchor. A rule wholly
		// in a group (?i:...) is folded too, when all its case variants have the same host rule and no rule before it that
		// stays in the automaton matches one of them. A rule that could have a host but is not folded gets an information
		// message (see getInfos()).
		void setKeywordsTable(bool on);
		inline bool hasKeywordsTable() const { return keywordsTable; }

		// Locations (off by default): the generated lexer gives the line and column of the current lexeme, by
		// getBeginLocation() and getEndLocation(), and has constructors taking a start location. lex() then reads
		// each lexeme a second time, to count its lines and columns. The automaton is the same.
		void setLocations(bool on);
		inline bool hasLocations() const { return locations; }

		// An information message of generateLexer() on a rule of the main context: neither an error nor a warning, it
		// changes nothing to the generation (a keyword left in the automaton, and why).
		struct Info
		{
			std::string ruleName;	// the lexeme name of the rule
			std::string message;
		};
		// The information messages of generateLexer().
		inline const std::vector<Info>& getInfos() const { return infos; }

		// A warning of generateLexer() on a rule: the lexer is generated, but the rule is probably a mistake. A rule that is
		// never accepted, because rules before it in its context match all its texts, is removed from the automaton with a
		// warning naming them. Its lexeme stays in the Lexeme enum, and an action may still report it with accept(). A rule
		// that matches no text at all ([[a]--[a]]) gets no warning.
		struct Warning
		{
			std::string contextName;	// the context of the rule, empty for the main context
			std::string ruleName;		// the name of the rule, unique within its context
			std::string message;
		};
		// The warnings of generateLexer(), in order of the rules.
		inline const std::vector<Warning>& getWarnings() const { return warnings; }

		// Generates the internal data structures of the lexer. Must be called before method generateFiles().
		// Can be called only once on a generator: a second call throws NanoLexerException.
		void generateLexer();

		// Generates the source files of the lexer. 
		// 'language' must be a subdirectory of directory 'lexer_sk'.
		// 'outputPath' is the directory that will contain the generated sources (created if needed): either absolute,
		// or relative to the directory of the running executable.
		// Throws NanoLexerException if the skeleton files cannot be found or the output cannot be written.
		void generateFiles(const std::string& language, const std::string& outputPath);

		std::string getDebugString();

		// Name given to the constructor: the generated class is <name>Lexer.
		inline const std::string& getLexerName() const { return lexerName; }

		// Add public menbers in the generated lexer class.
		// Replace the placeholder $(PublicMembers) in the skeleton file.
		void addPublicMembers(const std::string& code);

		// Add protected menbers in the generated lexer class.
		// Replace the placeholder $(ProtectedMembers) in the skeleton file.
		void addProtectedMembers(const std::string& code);

		// Add private menbers in the generated lexer class.
		// Replace the placeholder $(PrivateMembers) in the skeleton file.
		void addPrivateMembers(const std::string& code);

		// Set code copied verbatim before the lexer class, outside its namespace (e.g. #include directives, declarations
		// of the types used by the actions). Replace the placeholder $(Prologue) in the skeleton file.
		void addPrologue(const std::string& code);

		// Set code copied verbatim at the very end of the lexer class, in a public section (fields and methods used by
		// the actions). Replace the placeholder $(Members) in the skeleton file.
		void addMembers(const std::string& code);

		// Add members to the lexer state, the nested struct State of the generated lexer: the user data modified by
		// the actions. Every action, in any context, runs as a member of State and sees them unqualified; lexer-side
		// code (members added by addPublicMembers(), addMembers()...) reaches them through 'current'
		// (e.g. 'return current.line;'). The state is copied at each accept of the main context and restored on
		// rollback: State must stay copy-assignable, and copying these members must be correct and cheap enough.
		// Replace the placeholder $(StateMembers) in the skeleton file.
		void addStateMembers(const std::string& code);

		// Set how the generated lexer goes on after unknown text in the main context (default: SkipAttempt).
		void setUnknownRecovery(UnknownRecovery recovery);

		inline const std::string& getStateMembers() const { return stateMembers; }
		inline UnknownRecovery getUnknownRecovery() const { return unknownRecovery; }
		inline const std::string& getPrologue() const { return prologue; }
		inline const std::string& getMembers() const { return members; }

		// Add initialization statements run by the ctor of the generated lexer class, as a member of its state (see
		// addStateMembers()).
		// Replace the placeholder $(OnCreate) in the skeleton file.
		void addOnCreate(const std::string& code);

		// Add initialization statements run by the method lex() of the generated lexer class, before each lexeme is matched,
		// as a member of its state (see addStateMembers()).
		// Replace the placeholder $(OnStartLex) in the skeleton file.
		void addOnStartLex(const std::string& code);

		// Add statements in the method handling the matching of current context expressions. These statements 
		// are executed when no match was found.
		void addOnCurrentContextFailure(const std::string& code);

		// Set the default action: statements executed when a lexeme of the main context is matched by an expression
		// without code of its own (see Expression::addOnMatchCode()). The code may return a value from lex(); otherwise
		// the lexeme is ignored. Without default action, lex() returns the matched lexeme when there is no return type,
		// and ignores the lexeme with a return type (see setReturnType()).
		void addDefaultMainContextOnMatch(const std::string& code);

		// Set the return type of lex() (default: the Lexeme enum of the generated class). With a return type, an end of
		// input action is required (see addOnEof()) and the implicit default action does nothing.
		// Replace the placeholder $(ReturnType) in the skeleton file.
		void setReturnType(const std::string& type);

		// Set the end of input action: statements executed by lex() at the end of the input, never by the default
		// action. They should return a value from lex(), which is called again otherwise. Without end of input action,
		// lex() returns Lexeme::eof_ (only allowed without return type). Must be called in the main context.
		void addOnEof(const std::string& code);

		// Set the unknown text action: statements executed by lex() when text matching no expression of the main
		// context is found (getMatchString() returns it), never by the default action. The code may return a value from
		// lex(); otherwise the unknown text is skipped. Without unknown text action, lex() returns Lexeme::unknown_
		// without return type and skips the unknown text with a return type. Must be called in the main context: in
		// other contexts, see addOnCurrentContextFailure().
		void addOnUnknown(const std::string& code);

		inline const std::string& getReturnType() const { return returnType; }
		inline bool hasOnEof() const { return hasOnEofCode; }
		inline const std::string& getOnEof() const { return onEof; }
		inline bool hasOnUnknown() const { return hasOnUnknownCode; }
		inline const std::string& getOnUnknown() const { return onUnknown; }

		void addErrorMessage(const std::string& msg);
		void addErrorMessages(const std::vector<std::string>& msgs);
	private:
		// Memory of every syntax tree node and character set of this generator: the trees of its rules and macros, and
		// also the intermediate sets created while generateLexer() builds the DFA, which accumulate in it until the
		// generator is destroyed. A single arena keeps it simple: no lifetime rules between several arenas, and the
		// memory it holds is small for the lexers built here. Declared first, so that it is released last
		// (docs/adr/0001-syntax-tree-in-monotonic-arena.md).
		std::unique_ptr<RegularExpression::Arena>	arena;
		int								lexemeId;
		bool							throwEarly;
		std::vector<std::string>		errorMessages;
		std::vector<std::pair<std::string, std::string>> variables;
		std::string debugString;
		std::string lexerName;
		int lexemeCount;

		std::string publicMembers;
		std::string protectedMembers;
		std::string privateMembers;
		std::string prologue;
		std::string members;
		std::string stateMembers;
		UnknownRecovery unknownRecovery;
		std::string onCreate;
		std::string onStartLex;
		std::string defaultOnMatch;
		bool hasDefaultOnMatch;
		std::string returnType;	// empty: Lexeme
		std::string onEof;
		bool hasOnEofCode;
		std::string onUnknown;
		bool hasOnUnknownCode;
		std::map<std::string, std::string> contextName2contextFailure;

		std::map<std::string, std::string>														name2expr;
		std::set<std::string>																	contextNames;
		std::vector<std::tuple<std::string, std::vector<std::pair<std::string, Expression>>>>	contextsData;
		std::tuple<std::string, std::vector<std::pair<std::string, Expression>>>				currentContext;
		bool																					isCurrentContextDuplicate = false;	// declared again by newContext(), only with throwEarly == false
		std::map<std::string, Expression>														macros;
		std::vector<std::string>																declaredLexemes;
		bool																					isLexerGenerated = false;	// generateLexer() can be called once
		bool																					keywordsTable = false;
		bool																					locations = false;
		std::vector<Info>																		infos;
		std::vector<Warning>																	warnings;

		Expression* add2CurrentContext(const std::string& name, const std::string& expr);

		// Sets 'tree' to the tree of a macro of this generator, the one it has in a group (?i:...) if 'caseInsensitive'.
		// Returns false if the macro is unknown.
		bool findMacroTree(const std::string& name, bool caseInsensitive, RegularExpression::BaseLexerTreeNode*& tree);

		// Parses 'expr', resolving macro references with this generator's macros; syntax errors are added to the
		// error messages, suffixed with 'postfixMsg'. Never returns null. 'trailingTree' receives the
		// trailing context of a rule, or null if it has none; without it (a macro), an anchor or a trailing context is an error.
		// 'atLineStart', if given, tells whether the rule starts with the anchor '^'.
		RegularExpression::BaseLexerTreeNode* parse(const std::string& expr, const std::string& postfixMsg, RegularExpression::BaseLexerTreeNode** trailingTree = nullptr, bool* atLineStart = nullptr);

		// Parses the expression of a macro as in a group (?i:...). Reports no error: parse() has reported them.
		RegularExpression::BaseLexerTreeNode* parseCaseInsensitive(const std::string& expr);

		void closeContext();
	};

	// An exception NanoLexerException may be raised by LexerGenerator::generateLexer() for any inconsistency found in the model of the lexer.
	class NanoLexerException
	{
	public:
		NanoLexerException(const std::vector<std::string>& message);
		NanoLexerException(const std::string& message);

		inline const std::vector<std::string>& getMessages() const { return messages; }
	private:
		std::vector<std::string> messages;
	};
}
