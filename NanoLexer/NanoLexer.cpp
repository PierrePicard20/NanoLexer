// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
// Additional permission for the generated lexers: see LICENSES/NanoLexer-exception.txt

#include <iostream>
#include <fstream>
#include <memory>
#include <algorithm>
#include "../include/NanoLexer.h"
#include "shared.h"
#include "LexerBuilder.h"
#include "KeywordTables.h"
#include <filesystem>
#include <cassert>
#ifdef WIN32
#include <windows.h>

std::string getexepath()
{
	char result[MAX_PATH];
	return std::string(result, GetModuleFileName(NULL, result, MAX_PATH));
}
#else
#include <limits.h>
#include <unistd.h>

std::string getexepath()
{
	char result[PATH_MAX];
	ssize_t count = readlink("/proc/self/exe", result, PATH_MAX);
	return std::string(result, (count > 0) ? count : 0);
}
#endif

namespace
{
	bool checkName(const std::string& name, NanoLexer::LexerGenerator& lexgen)
	{
		if (name.empty())
		{
			lexgen.addErrorMessage("Invalid empty name");
			return false;
		}
		int count = 0;
		for (auto c : name)
		{
			if (count == 0)
			{
				if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c == '_')))
				{
					std::string msg = "Invalid identifier '";
					msg += name;
					msg += "'";
					lexgen.addErrorMessage(msg);
					return false;
				}
			}
			else
			{
				if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c == '_')))
				{
					std::string msg = "Invalid identifier '";
					msg += name;
					msg += "'";
					lexgen.addErrorMessage(msg);
					return false;
				}
			}
			count++;
		}
		return true;
	}

	bool checkExpressionAndName(const std::string& name, const std::string& expr, NanoLexer::LexerGenerator& lexgen)
	{
		if (expr.empty())
		{
			lexgen.addErrorMessage("Invalid empty expression");
			return false;
		}
		return checkName(name, lexgen);
	}

	const char* mainContextName = "main_context";

	// The warning on a hidden rule. 'acceptedNames' are the names of the rules accepted in its place, in order of priority.
	std::string hiddenRuleMessage(const std::string& name, const std::vector<std::string>& acceptedNames)
	{
		std::string names;
		for (const auto& accepted : acceptedNames)
			names += (names.empty() ? "'" : ", '") + accepted + "'";
		const bool several = acceptedNames.size() > 1;
		return "rule '" + name + "' is removed from the automaton: it is never accepted, the " + (several ? "rules " : "rule ") + names
			+ " before it " + (several ? "match" : "matches") + " all its texts";
	}

	// A keyword text (printable ASCII) as the content of a C++ string literal.
	std::string toCppLiteral(const std::u32string& text)
	{
		std::string literal;
		for (auto c : text)
		{
			if (c == '\\' || c == '"')
				literal += '\\';
			literal += (char)c;
		}
		return literal;
	}

	// The type of a keyword table of the generated lexer, '_nl_<kind>Keywords', and the function making one. 'hashed' is
	// the value hashed for a character _nl_c, 'equality' the type comparing two texts.
	std::string keywordTableTypeCode(const std::string& kind, const std::string& hashed, const std::string& equality)
	{
		const std::string type = "_nl_" + kind + "Keywords";
		const std::string hash = "_nl_" + kind + "KeywordHash";
		return R"(        struct )" + hash + R"(
        {
            using is_transparent = void;    // looked up with the match string, without a copy
            std::size_t operator()(std::basic_string_view<CharT, Traits> _nl_s) const
            {
                std::size_t _nl_h = 2166136261u;    // FNV-1a
                for (CharT _nl_c : _nl_s)
                    _nl_h = (_nl_h ^ (std::size_t))" + hashed + R"() * 16777619u;
                return _nl_h;
            }
        };
        using )" + type + R"( = std::unordered_map<std::basic_string<CharT, Traits>, Lexeme, )" + hash + ", " + equality + R"(>;

        // The keywords are printable ASCII: each character is one code unit, whatever CharT.
        static )" + type + " _nl_make" + kind + R"(Keywords(std::initializer_list<std::pair<const char*, Lexeme>> _nl_list)
        {
            )" + type + R"( _nl_keywords;
            for (const auto& [_nl_text, _nl_lexeme] : _nl_list)
                _nl_keywords.emplace(std::basic_string<CharT, Traits>(_nl_text, _nl_text + std::char_traits<char>::length(_nl_text)), _nl_lexeme);
            return _nl_keywords;
        }

)";
	}

	// The members of the generated lexer for the keyword tables: a table of the exact keywords of every host rule and a
	// table of the case-insensitive ones, each only if it has keywords, looked up by _nl_findKeyword() once the match is
	// final. 'hostCases' are the cases of the host rules, 'exactEntries' and 'anyCaseEntries' the entries of the tables.
	std::string keywordTablesCode(const std::string& hostCases, const std::string& exactEntries, const std::string& anyCaseEntries)
	{
		std::string code = R"(

        // Keyword tables (%keywords_table): the match of a host rule found in its table is the lexeme of the keyword.
)";
		if (!exactEntries.empty())
			code += keywordTableTypeCode("", "_nl_c", "std::equal_to<>");
		if (!anyCaseEntries.empty())
			code += R"(        // The case-insensitive keywords: compared without regard to case, in ASCII only.
        static CharT _nl_lowerCase(CharT _nl_c)
        {
            return (_nl_c >= CharT('A') && _nl_c <= CharT('Z')) ? CharT(_nl_c + ('a' - 'A')) : _nl_c;
        }
        struct _nl_AnyCaseEqual
        {
            using is_transparent = void;
            bool operator()(std::basic_string_view<CharT, Traits> _nl_a, std::basic_string_view<CharT, Traits> _nl_b) const
            {
                if (_nl_a.size() != _nl_b.size())
                    return false;
                for (std::size_t _nl_i = 0; _nl_i < _nl_a.size(); _nl_i++)
                    if (_nl_lowerCase(_nl_a[_nl_i]) != _nl_lowerCase(_nl_b[_nl_i]))
                        return false;
                return true;
            }
        };
)" + keywordTableTypeCode("AnyCase", "_nl_lowerCase(_nl_c)", "_nl_AnyCaseEqual");
		code += R"(        // Once the match is final (after a rollback), before its action: the match of a host rule may be a keyword. The
        // text of a keyword ends a match of its own host rule only, so )" + std::string(anyCaseEntries.empty() ? "one table serves" : "these tables serve") + R"( them all. The match of another
        // rule may have the text of a keyword (r$ at the end of the input, r/s once s is given back): it is not looked up.
        void _nl_findKeyword()
        {
            switch (_nl_accepted)
            {
)" + hostCases + R"(                break;
            default:
                return;
            }
)";
		if (!exactEntries.empty())
			code += R"(            static const _nl_Keywords _nl_keywords = _nl_makeKeywords({
)" + exactEntries + R"(            });
            auto _nl_k = _nl_keywords.find(getMatchString());
            if (_nl_k != _nl_keywords.end())
)" + (anyCaseEntries.empty() ? R"(                _nl_accepted = _nl_k->second;
)" : R"(            {
                _nl_accepted = _nl_k->second;
                return;     // an exact keyword comes before a case-insensitive one that matches its text
            }
)");
		if (!anyCaseEntries.empty())
			code += R"(            static const _nl_AnyCaseKeywords _nl_anyCaseKeywords = _nl_makeAnyCaseKeywords({
)" + anyCaseEntries + R"(            });
            auto _nl_a = _nl_anyCaseKeywords.find(getMatchString());
            if (_nl_a != _nl_anyCaseKeywords.end())
                _nl_accepted = _nl_a->second;
)";
		return code + "        }";
	}

	// The placeholders of the skeleton for the locations (%locations), each with its code. They stand at the end of
	// existing lines or inside them: without the option they are empty and the header is unchanged.
	std::vector<std::pair<std::string, std::string>> locationsCode(const std::string& lexerName)
	{
		const auto lexer = lexerName + "Lexer";
		return {
			{ "$(LocationType)", R"(

        // A point of the input, both numbers starting at 1. A column counts characters, as the rules read them (a UTF-8
        // sequence, a surrogate pair, a tab or a byte order mark is one character): it is not a displayed width.
        // A new line starts after each line end read by the lexer: '\n', and those of the option lineEnds.
        struct Location
        {
            int line = 1;
            int column = 1;
        };)" },
			{ "$(LocationStateMembers)", R"(
            inline Location getBeginLocation() const { return _nl_lexer->getBeginLocation(); }
            // Not in a pushed-context action (an assert checks it).
            inline Location getEndLocation() const { return _nl_lexer->getEndLocation(); })" },
			{ "$(LocationConstructors)", R"(
        // The input is a fragment of a larger text, where it begins at 'start'. The start column applies to the first
        // line only. If it is not 1, the input begins in the middle of a line: a rule ^r does not match there.
        )" + lexer + "(const _nl_String& in, Location start) : " + lexer + R"((in, Options{}, start) {}
        )" + lexer + "(const _nl_String& in, Options options) : " + lexer + "(in, options, Location{}) {}" },
			{ "$(LocationParameter)", ", Location start" },
			{ "$(LocationInitializers)", ", _nl_startsLine{ start.column == 1 }, _nl_beginLocation{ start }, _nl_endPoint{ in.cbegin() }, _nl_endLocation{ start }" },
			{ "$(LocationCheck)", R"(
            assert(start.line >= 1 && start.column >= 1 && "the start location is before 1:1");)" },
			{ "$(LocationAccessors)", R"(

        // Beginning of the current lexeme and its end, just after its last character, until the next call to lex(). At the
        // end of the input (eof_), both are the location after the last character.
        Location getBeginLocation() const { return _nl_beginLocation; }
        // Not in a pushed-context action: it reads the lexeme again from its beginning, which would take a quadratic time
        // if called at each match of a long lexeme.
        // Not thread-safe, although const: two threads may not call it on one lexer at the same time.
        Location getEndLocation() const
        {
            assert(!_nl_inAutomaton && "getEndLocation() in a pushed-context action");
            return _nl_locateEnd();
        })" },
			{ "$(LocationNextLexeme)", R"(
                _nl_beginLocation = _nl_locateEnd();    // a lexeme begins where the previous one ends)" },
			{ "$(LocationGuard)", "_nl_AutomatonGuard _nl_guard{ _nl_inAutomaton }; " },
			{ "$(LocationLineStart)", R"(
            if (pos == _nl_begin)
                return _nl_startsLine;)" },
			// before the states: an initializer of a %state member may ask for a location
			{ "$(LocationFields)", R"(
        const bool      _nl_startsLine;     // the start column is 1: the input begins at the beginning of a line
        Location        _nl_beginLocation;  // of the current lexeme
        // The last end located, and its location: read again only if an action moves the end.
        mutable typename _nl_String::const_iterator _nl_endPoint;
        mutable Location _nl_endLocation;
        bool            _nl_inAutomaton = false;    // the automaton is running, with the pushed-context actions)" },
			{ "$(LocationMembers)", R"(

        // Sets _nl_inAutomaton while the automaton runs, also when an action throws.
        struct _nl_AutomatonGuard
        {
            bool& _nl_flag;
            explicit _nl_AutomatonGuard(bool& _nl_f) : _nl_flag{ _nl_f } { _nl_flag = true; }
            ~_nl_AutomatonGuard() { _nl_flag = false; }
            _nl_AutomatonGuard(const _nl_AutomatonGuard&) = delete;
            _nl_AutomatonGuard& operator=(const _nl_AutomatonGuard&) = delete;
        };

        // The location of the end of the text read in the current lexeme. The characters are read again by _nl_get(), from
        // the beginning of the lexeme.
        Location _nl_locateEnd() const
        {
            const int _nl_length = current._nl_nbRead;
            if (_nl_endPoint == _nl_start + _nl_length)
                return _nl_endLocation;
            // some text was read: lex() was called, so the lexer is not a const object
            auto& _nl_reader = const_cast<_nl_State&>(current);
            Location _nl_location = _nl_beginLocation;
            _nl_reader._nl_nbRead = 0;
            while (_nl_reader._nl_nbRead < _nl_length)
            {
                if (_nl_reader._nl_get() == '\n')
                    _nl_location.line++, _nl_location.column = 1;
                else
                    _nl_location.column++;
            }
            _nl_reader._nl_nbRead = _nl_length;
            _nl_endPoint = _nl_start + _nl_length;
            _nl_endLocation = _nl_location;
            return _nl_location;
        })" },
		};
	}
}

namespace NanoLexer
{
	// class NanoLexer::Expression
	LexerGenerator::Expression::Expression(const std::string& name, const std::string& expr, LexerGenerator& lg)
		:name{ name }, expr{ expr }, hasMatchCode{ false }, action{ ActionOnMatch::none }, lexerGenerator{ lg }
	{
	}

	LexerGenerator::Expression* LexerGenerator::Expression::setPushContext(const std::string& name)
	{
		action = ActionOnMatch::push;
		pushedContext = name;
		return this;
	}

	LexerGenerator::Expression* LexerGenerator::Expression::setPopAction()
	{
		action = ActionOnMatch::pop;
		pushedContext.clear();
		return this;
	}

	LexerGenerator::Expression* LexerGenerator::Expression::addOnMatchCode(const std::string& code)
	{
		matchCode = code;
		hasMatchCode = true;
		return this;
	}

	bool LexerGenerator::findMacroTree(const std::string& name, bool caseInsensitive, RegularExpression::BaseLexerTreeNode*& tree)
	{
		auto macro = getMacro(name);
		if (!macro)
			return false;
		tree = caseInsensitive ? macro->caseInsensitiveTree : macro->tree;
		return true;
	}

	RegularExpression::BaseLexerTreeNode* LexerGenerator::parse(const std::string& expr, const std::string& postfixMsg, RegularExpression::BaseLexerTreeNode** trailingTree, bool* atLineStart)
	{
		MacroLookup macros = std::bind_front(&LexerGenerator::findMacroTree, this);
		ParseContext context(*arena, macros, postfixMsg, trailingTree != nullptr);
		auto tree = parseString(expr.c_str(), context);
		if (trailingTree)
			*trailingTree = context.trailingNode;
		if (atLineStart)
			*atLineStart = context.atLineStart;
		addErrorMessages(context.errorMessages);
		return tree;
	}

	RegularExpression::BaseLexerTreeNode* LexerGenerator::parseCaseInsensitive(const std::string& expr)
	{
		MacroLookup macros = std::bind_front(&LexerGenerator::findMacroTree, this);
		ParseContext context(*arena, macros, "", false);
		context.caseInsensitiveDepth = 1;
		return parseString(expr.c_str(), context);
	}

	// class NanoLexer
	LexerGenerator::LexerGenerator(const std::string& name, bool throwEarly_)
		:arena{ std::make_unique<RegularExpression::Arena>() }, lexemeCount{ 0 }, hasDefaultOnMatch{ false }, hasOnEofCode{ false }, hasOnUnknownCode{ false }, unknownRecovery{ UnknownRecovery::SkipAttempt }, currentContext{ mainContextName , {} }, lexerName{ name }, throwEarly{ throwEarly_ }
	{
		variables.emplace_back("$(LexerName)", name);
		lexemeId = 1;
	}

	LexerGenerator::~LexerGenerator() = default;

	LexerGenerator::Expression* LexerGenerator::addMacro(const std::string& expr, const std::string& name)
	{
		if (!checkExpressionAndName(name, expr, *this))
			return nullptr;

		auto macro = getMacro(name);
		if (macro)
			return nullptr;
		std::string postfixMsg = " in macro '";
		postfixMsg += name;
		postfixMsg += "'";
		// parsed before the macro is added, so that a reference to itself is an unknown macro
		auto tree = parse(expr, postfixMsg);
		// what the macro matches in a group (?i:...) cannot be derived from its tree, where the classes are already computed
		auto caseInsensitiveTree = parseCaseInsensitive(expr);
		auto i = macros.emplace(name, Expression(name, expr, *this)).first;
		i->second.tree = tree;
		i->second.caseInsensitiveTree = caseInsensitiveTree;
		return &i->second;
	}

	LexerGenerator::Expression* LexerGenerator::getMacro(const std::string& name)
	{
		auto i = macros.find(name);
		if (i == macros.end())
			return nullptr;
		else
			return &i->second;
	}

	namespace
	{
		const std::string positionalNamePrefix = "_lexeme_";
	}

	std::string LexerGenerator::lettersOnlyName(const std::string& expr)
	{
		// typically a keyword
		auto isLetter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
		const std::string group = "(?i:";
		const bool isGroup = expr.starts_with(group) && expr.ends_with(')');
		const auto letters = isGroup ? expr.substr(group.size(), expr.size() - group.size() - 1) : expr;
		if (!letters.empty() && std::all_of(letters.begin(), letters.end(), isLetter))
			return letters;
		return "";
	}

	bool LexerGenerator::isPredefinedLexemeName(const std::string& name)
	{
		return name == "eof" || name == "unknown";
	}

	bool LexerGenerator::isPositionalName(const std::string& name)
	{
		return name.starts_with(positionalNamePrefix);
	}

	LexerGenerator::Expression* LexerGenerator::addExpression(const std::string& expr, const std::string& name)
	{
		std::string name_ = name;

		if (name_.empty())
		{
			name_ = lettersOnlyName(expr);
			// eof_ and unknown_ are already elements of the Lexeme enum, which has only main-context lexemes
			if (isPredefinedLexemeName(name_) && std::get<0>(currentContext) == mainContextName && !isCurrentContextDuplicate)
			{
				addErrorMessage("Generated lexeme name '" + name_ + "' conflicts with the predefined lexeme '" + name_ + "_', give the expression a name");
				return nullptr;
			}
			if (name_.empty())
				name_ = positionalNamePrefix + std::to_string(lexemeId);
		}
		if (!checkExpressionAndName(name_, expr, *this))
			return nullptr;

		lexemeId++;
		if (name2expr.find(name_) == name2expr.end())
			name2expr.emplace(name_, expr);

		auto expreg = add2CurrentContext(name_, expr);
		if (!expreg)
			return nullptr;
		std::string postfixMsg = " in expression '";
		postfixMsg += name_;
		postfixMsg += "'";
		RegularExpression::BaseLexerTreeNode* trailingTree = nullptr;
		expreg->tree = parse(expr, postfixMsg, &trailingTree, &expreg->atLineStart);
		if (trailingTree)
		{
			std::vector<std::string> errors;
			if (expreg->tree->nullable())
			{
				// a lexeme of length 0
				auto isLineEnd = dynamic_cast<RegularExpression::LineEndNode*>(trailingTree) != nullptr;
				errors.push_back((isLineEnd ? "end-of-line anchor: r$, r must not match the empty text" : "trailing context: r must not match the empty text") + postfixMsg);
			}
			auto giveBack = RegularExpression::GiveBack::of(*expreg->tree, *trailingTree);
			if (!giveBack)
				errors.push_back("variable trailing context: r or s must have a fixed length" + postfixMsg);
			if (errors.empty())
			{
				expreg->trailingTree = trailingTree;
				expreg->giveBack = arena->make<RegularExpression::GiveBack>(*giveBack);
			}
			addErrorMessages(errors);
		}
		return expreg;
	}

	void LexerGenerator::declareLexeme(const std::string& name)
	{
		if (!checkName(name, *this))
			return;
		if (isPredefinedLexemeName(name))
			addErrorMessage("Declared lexeme name '" + name + "' conflicts with the predefined lexeme '" + name + "_'");
		else if (isPositionalName(name))
			addErrorMessage("Declared lexeme name '" + name + "' is reserved for generated names");
		else if (std::find(declaredLexemes.begin(), declaredLexemes.end(), name) != declaredLexemes.end())
			addErrorMessage("Duplicate declared lexeme '" + name + "'");
		else
			declaredLexemes.push_back(name);
	}

	LexerGenerator::Expression* LexerGenerator::addVerbatimExpression(const std::string& expr, const std::string& name)
	{
		// between quotes, only '\' and '"' are not themselves
		std::string verbatimStr = "\"";
		for (auto c : expr)
		{
			if (c == '\\' || c == '"')
				verbatimStr += '\\';
			verbatimStr += c;
		}
		verbatimStr += "\"";
		name2expr.emplace(name, expr);
		return addExpression(verbatimStr, name);
	}

	LexerGenerator::Expression* LexerGenerator::getExpression(const std::string& name)
	{
		for (auto& pair : std::get<1>(currentContext))
		{
			if (pair.first == name)
			{
				return &(pair.second);
			}
		}
		return nullptr;
	}

	void LexerGenerator::addErrorMessage(const std::string& msg)
	{
		if (throwEarly)
			throw NanoLexerException(msg);
		else
			errorMessages.emplace_back(msg);
	}

	void LexerGenerator::addErrorMessages(const std::vector<std::string>& msgs)
	{
		if (msgs.empty())
			return;

		if (throwEarly)
		{
			throw NanoLexerException(msgs);
		}
		else
		{
			for (const auto& str : msgs)
				errorMessages.emplace_back(str);
		}
	}

	void LexerGenerator::newContext(const std::string& name)
	{
		// the main context is declared by the constructor, but is not in contextNames: it cannot be pushed
		auto isDuplicate = (name == mainContextName || contextNames.find(name) != contextNames.end());
		if (isDuplicate)
		{
			std::string msg = "Duplicate context name : '";
			msg += name;
			msg += "'";
			addErrorMessage(msg);	// with throwEarly, throws before the current context is closed
		}
		closeContext();
		std::get<0>(currentContext) = name;
		isCurrentContextDuplicate = isDuplicate;
		if (!isDuplicate)
			contextNames.insert(name);
	}

	std::string normalizeExpression(const std::string& expr)
	{
		std::string ret;
		for (auto c : expr)
		{
			switch (c)
			{
			case '\r': ret += "\\\\r"; break;
			case '\n': ret += "\\\\n"; break;
			case '\t': ret += "\\\\t"; break;
			case '\v': ret += "\\\\v"; break;
			case '\b': ret += "\\\\b"; break;
			case '\f': ret += "\\\\f"; break;
			case '\a': ret += "\\\\a"; break;
			case '\\': ret += "\\\\"; break;
			case '"': ret += "\\\""; break;	// nanolex quotes verbatim patterns
			default: ret += c;
			}
		}
		return ret;
	}

	void LexerGenerator::generateLexer()
	{
		// the rules have been moved out of the current context, and their trees given end markers, by the first call
		if (isLexerGenerated)
			throw NanoLexerException("generateLexer() already called");
		isLexerGenerated = true;

		// a context declared by newContext() is built even without rules, so that it is reported below;
		// the main context is added only if it has rules
		if (std::get<1>(currentContext).size() || std::get<0>(currentContext) != mainContextName)
			closeContext();

		int id = 1;
		std::string source;
		std::string declarations;
		std::ostringstream lexNames, nameCases, exprCases, onMatch;
		std::map<std::string, std::unique_ptr<RegularExpression::LexerContext>> contexts;
		// the rules of the main context as the keyword tables see them, by id, and the tables chosen
		std::map<int, RegularExpression::KeywordCandidate> keywordCandidates;
		std::map<int, std::vector<int>> keywordTables;
		// an element of the Lexeme enum, with its cases of getLexemeName() and getLexemeExpression()
		auto addLexeme = [&](const std::string& name, const std::string& expression) {
			if (lexNames.tellp() > 0)
			{
				lexNames << std::endl << "            ";
				nameCases << std::endl << "                ";
				exprCases << std::endl << "                ";
			}
			lexNames << name << "_,";
			nameCases << "case Lexeme::" << name << "_: return \"" << name << "\";";
			exprCases << "case Lexeme::" << name << "_: return \"" << expression << "\";";
		};

		debugString = "";
		lexemeCount = 0;
		for (auto& context : contextsData)
		{
			std::vector<RegularExpression::BaseLexerTreeNode*>  expRegTrees;
			std::vector<RegularExpression::BaseLexerTreeNode*>  plainTrees;		// the rules without the anchor '^'
			std::vector<int> treeIds;	// the id of each tree of expRegTrees
			std::set<int> popIds;
			RegularExpression::GiveBacks giveBacks;
			auto& expressions = std::get<1>(context);
			auto& contextName = std::get<0>(context);
			auto isMainContext = (contextName == mainContextName);
			for (auto& expr : expressions)
			{
				switch (expr.second.getAction())
				{
				case ActionOnMatch::pop:
					if (contextName == mainContextName)
					{
						std::string msg = "Cannot set a pop action in main context on expression '";
						msg += expr.first;
						msg += "'";
						addErrorMessage(msg);
					}
					popIds.insert(id);
					break;
				case ActionOnMatch::push:
					auto& pushedName = expr.second.getPushedContext();
					if (contextNames.find(pushedName) == contextNames.end())
					{
						std::string msg = "Unknown context name : '";
						msg += pushedName;
						msg += "'";
						addErrorMessage(msg);
					}
					break;
				}

				// an action without return ends with a break: the lexeme is ignored and lex() loops to the next one
				if (expr.second.hasMatchCode && isMainContext)
				{
					onMatch << "                case Lexeme::" << expr.second.getName() << "_:" << std::endl;
					onMatch << "                    {" << expr.second.matchCode << "}" << std::endl;
					onMatch << "                    break;" << std::endl;
				}
				if (isMainContext)
					addLexeme(expr.first, normalizeExpression(name2expr.find(expr.first)->second));
				auto tree = expr.second.tree;
				auto trailingTree = expr.second.trailingTree;
				if (isMainContext && keywordsTable)
				{
					// before the end marker is added to the tree
					RegularExpression::KeywordCandidate candidate{ id, expr.first };
					auto isLineEnd = dynamic_cast<RegularExpression::LineEndNode*>(trailingTree) != nullptr;
					auto written = RegularExpression::writtenText(tree);
					if (written && trailingTree && !isLineEnd)
					{
						auto trailing = RegularExpression::writtenText(trailingTree);
						if (trailing)
							written->append(*trailing);
						else
							written.reset();
					}
					candidate.text = std::move(written);
					candidate.push = expr.second.getAction() == ActionOnMatch::push;
					candidate.trailingContext = trailingTree && !isLineEnd;
					candidate.lineEnd = isLineEnd;
					candidate.lineStart = expr.second.atLineStart;
					keywordCandidates.emplace(id, std::move(candidate));
				}
				auto concatNode = dynamic_cast<RegularExpression::ConcatNode*>(tree);
				if (!concatNode)
				{
					concatNode = arena->make<RegularExpression::ConcatNode>(*arena);
					concatNode->addChild(tree);
				}
				// the trailing context takes part in the match, then is given back by the generated code
				if (trailingTree)
				{
					concatNode->addChild(trailingTree);
					giveBacks.emplace(id, *expr.second.giveBack);
				}
				concatNode->addChild(arena->make<RegularExpression::EndNode>(*arena, id));
				expRegTrees.push_back(concatNode);
				treeIds.push_back(id);
				if (!expr.second.atLineStart)
					plainTrees.push_back(concatNode);
				id++;
			}
			auto pair = contexts.emplace(contextName, std::make_unique<RegularExpression::LexerContext>(contextName, isMainContext, (int)expressions.size(), popIds, giveBacks, *arena));
			assert(pair.second);
			auto* lexerContext = pair.first->second.get();
			lexerContext->setExpRegList(expRegTrees, plainTrees);
			auto removeRules = [&](const std::set<int>& ids) {
				std::set<RegularExpression::BaseLexerTreeNode*> removedTrees;
				for (size_t i = 0; i < treeIds.size(); i++)
					if (ids.count(treeIds[i]))
						removedTrees.insert(expRegTrees[i]);
				auto isRemoved = [&](RegularExpression::BaseLexerTreeNode* tree) { return removedTrees.count(tree) > 0; };
				std::erase_if(expRegTrees, isRemoved);
				std::erase_if(plainTrees, isRemoved);
				std::erase_if(treeIds, [&](int treeId) { return ids.count(treeId) > 0; });
			};
			// The hidden rules leave the automaton first, so that the keywords are chosen without them. For them alone, it
			// is not built again: its minimization leaves no trace of them.
			std::set<int> hiddenIds;
			const int firstId = id - (int)expressions.size();
			for (const auto& [hiddenId, acceptedIds] : lexerContext->findHiddenRules())
			{
				hiddenIds.insert(hiddenId);
				keywordCandidates.erase(hiddenId);
				std::vector<std::string> acceptedNames;
				for (auto acceptedId : acceptedIds)
					acceptedNames.push_back(expressions[acceptedId - firstId].first);
				const auto& name = expressions[hiddenId - firstId].first;
				warnings.push_back({ isMainContext ? "" : contextName, name, hiddenRuleMessage(name, acceptedNames) });
			}
			removeRules(hiddenIds);
			// the keywords of a table leave the automaton
			if (isMainContext && keywordsTable && !expRegTrees.empty())
			{
				std::vector<RegularExpression::KeywordCandidate> candidates;
				for (const auto& [candidateId, candidate] : keywordCandidates)
					candidates.push_back(candidate);
				auto folding = RegularExpression::foldKeywords(*arena->make<RegularExpression::OrNode>(*arena, expRegTrees), candidates);
				for (const auto& [ruleId, message] : folding.infos)
					infos.push_back({ keywordCandidates.at(ruleId).name, message });
				keywordTables = std::move(folding.tables);
				std::set<int> foldedIds;
				for (const auto& [hostId, keywordIds] : keywordTables)
					foldedIds.insert(keywordIds.begin(), keywordIds.end());
				if (!foldedIds.empty())
				{
					removeRules(foldedIds);
					lexerContext->setExpRegList(expRegTrees, plainTrees);
				}
			}
			if (!isMainContext && expressions.empty())
				addErrorMessage("Context '" + contextName + "' has no rule");
			// a pushed context returns to its caller only through a pop rule: without one, it can only fail
			else if (!isMainContext && popIds.empty())
				addErrorMessage("Context '" + contextName + "' has no pop rule (setPopAction())");
			lexerContext->ComputeLexer();

			lexemeCount += lexerContext->getLexemeCount();
		}
		// the declared lexemes follow the lexemes of the rules; a clash with a rule is checked here, whatever the order of
		// the calls
		if (!contextsData.empty() && std::get<0>(contextsData.front()) == mainContextName)
			for (const auto& name : declaredLexemes)
				for (const auto& expr : std::get<1>(contextsData.front()))
					if (expr.first == name)
						addErrorMessage("Declared lexeme '" + name + "' conflicts with the lexeme of a main-context rule");
		for (const auto& name : declaredLexemes)
			addLexeme(name, "<DECLARED>");
		// end of input and unknown text have their own cases: they never reach the default action
		onMatch << "                case Lexeme::eof_:" << std::endl;
		if (hasOnEofCode)
		{
			onMatch << "                    {" << onEof << "}" << std::endl;
			onMatch << "                    break;" << std::endl;
		}
		else
		{
			if (!returnType.empty())
				addErrorMessage("Missing end of input action (addOnEof()) with return type '" + returnType + "'");
			onMatch << "                    return Lexeme::eof_;" << std::endl;
		}
		onMatch << "                case Lexeme::unknown_:" << std::endl;
		if (hasOnUnknownCode)
			onMatch << "                    {" << onUnknown << "}" << std::endl;
		if (hasOnUnknownCode || !returnType.empty())
			onMatch << "                    break;" << std::endl;	// the unknown text is skipped
		else
			onMatch << "                    return Lexeme::unknown_;" << std::endl;
		onMatch << "                default:" << std::endl;
		if (hasDefaultOnMatch)
		{
			onMatch << "                    {" << defaultOnMatch << "}" << std::endl;
			onMatch << "                    break;" << std::endl;
		}
		else if (returnType.empty())
			onMatch << "                    return getAcceptedLexeme();" << std::endl;
		else
			onMatch << "                    break;" << std::endl;	// the lexeme is ignored

		std::map<int, std::string>	id2OnMatchCode;
		// the tables of the large sets, shared by all the contexts
		RegularExpression::LargeSets largeSets;
		id = 1;
		for (auto& context : contextsData)
		{
			auto& currentContextName = std::get<0>(context);
			auto iter = contexts.find(currentContextName);
			assert(iter != contexts.end());
			auto* currentContext = iter->second.get();

			auto& expressions = std::get<1>(context);
			id2OnMatchCode.clear();
			for (auto& expr : expressions)
			{
				if (expr.second.getAction() == ActionOnMatch::push)
				{
					auto& pushedContextName = expr.second.getPushedContext();
					auto iter = contexts.find(pushedContextName);
					// an unknown context is already reported by the first loop: the error is thrown at the end
					if (iter != contexts.end())
						currentContext->addPushContext(id, iter->second.get());
				}
				// main-context actions are emitted in lex(), the other ones in their context method
				if (currentContextName != mainContextName && expr.second.hasMatchCode)
					id2OnMatchCode.emplace(id, expr.second.matchCode);
				id++;
			}
			declarations += currentContext->declareToCpp();
			auto iterFailure = contextName2contextFailure.find(currentContextName);
			std::string contextFailure = (iterFailure != contextName2contextFailure.end()) ? iterFailure->second: "";
			source += currentContext->bodyToCpp(contextFailure, id2OnMatchCode, largeSets);
			// once its pushed contexts are known: the dump shows them
			debugString += currentContext->getDebugString();
			// each keyword table follows the states of the main context: host id, then each keyword text and its id
			if (currentContextName == mainContextName)
			{
				for (const auto& [hostId, keywordIds] : keywordTables)
				{
					debugString += "keywords(" + std::to_string(hostId) + "):";
					for (size_t k = 0; k < keywordIds.size(); k++)
					{
						const auto& text = *keywordCandidates.at(keywordIds[k]).text;
						debugString += k ? "," : "";
						debugString += text.isCaseInsensitive() ? "(?i:" : "";
						for (auto c : text.text())
							debugString += (char)c;		// printable ASCII
						debugString += text.isCaseInsensitive() ? ")" : "";
						debugString += "->" + std::to_string(keywordIds[k]);
					}
					debugString += ";\n";
				}
			}
		}
		std::string hostCases;
		std::string exactEntries, anyCaseEntries;
		for (const auto& [hostId, keywordIds] : keywordTables)
		{
			hostCases += "            case Lexeme::" + keywordCandidates.at(hostId).name + "_:\n";
			for (auto keywordId : keywordIds)
			{
				const auto& keyword = keywordCandidates.at(keywordId);
				auto& entries = keyword.text->isCaseInsensitive() ? anyCaseEntries : exactEntries;
				entries += entries.empty() ? "" : ",\n";
				entries += "                {\"" + toCppLiteral(keyword.text->text()) + "\", Lexeme::" + keyword.name + "_}";
			}
		}
		for (auto* entries : { &exactEntries, &anyCaseEntries })
			*entries += entries->empty() ? "" : "\n";
		// nothing at all without table: the header is the same as without the option
		variables.emplace_back("$(KeywordIncludes)", keywordTables.empty() ? "" : "\n#include <functional>\n#include <unordered_map>");
		variables.emplace_back("$(KeywordLookup)", keywordTables.empty() ? "" : "\n                    _nl_findKeyword();");
		variables.emplace_back("$(KeywordTables)", keywordTables.empty() ? "" : keywordTablesCode(hostCases, exactEntries, anyCaseEntries));
		// nothing without a large set: the header is the same as before tables existed
		variables.emplace_back("$(LargeSets)", largeSets.toCpp());
		// nothing without the option: the header is unchanged
		for (const auto& [placeholder, code] : locationsCode(lexerName))
			variables.emplace_back(placeholder, locations ? code : "");
		variables.emplace_back("$(PublicMembers)", publicMembers);
		variables.emplace_back("$(ProtectedMembers)", protectedMembers);
		variables.emplace_back("$(PrivateMembers)", privateMembers);
		variables.emplace_back("$(OnCreate)", onCreate);
		variables.emplace_back("$(OnStartLex)", onStartLex);
		variables.emplace_back("$(LexCases)", onMatch.str());
		// recovery after unknown text in the main context, in lex()
		if (unknownRecovery == UnknownRecovery::SkipOneChar)
			variables.emplace_back("$(UnknownRecovery)", "                    current = _nl_saved;    // the effects of the attempt are undone\n"
				"                    current._nl_get();      // the unknown lexeme is its first character");
		else
			variables.emplace_back("$(UnknownRecovery)", "                    _nl_saved = current;    // the unknown lexeme is the text read by the attempt");

		variables.emplace_back("$(Declarations)", declarations);
		variables.emplace_back("$(LexerContextsMethods)", source);
		variables.emplace_back("$(LexemeNames)", lexNames.str());
		variables.emplace_back("$(GetLexemeNamesCases)", nameCases.str());
		variables.emplace_back("$(GetLexemeExpressionsCases)", exprCases.str());
		// user code last, so that it is not searched for the other placeholders
		variables.emplace_back("$(Prologue)", prologue);
		variables.emplace_back("$(Members)", members);
		variables.emplace_back("$(StateMembers)", stateMembers);
		variables.emplace_back("$(ReturnType)", returnType.empty() ? "Lexeme" : returnType);

		if (!errorMessages.empty())
			throw NanoLexerException(errorMessages);
	}

	std::string readFile(const std::filesystem::path& file)
	{
		std::ostringstream skeleton;
		std::ifstream sk(file.string());
		for (std::string line; std::getline(sk, line); ) {
			skeleton << line << std::endl;
		}
		sk.close();
		return skeleton.str();
	}

	void writeFile(const std::filesystem::path& file, const std::string& str)
	{
		std::ofstream myfile;
		myfile.open(file.string());
		if (!myfile)
			throw NanoLexerException("Cannot open file for writing: " + file.string());
		myfile << str;
		myfile.close();
		if (!myfile)
			throw NanoLexerException("Error while writing file: " + file.string());
	}

	void LexerGenerator::generateFiles(const std::string& language, const std::string& outputPath)
	{
		std::filesystem::path exePath = getexepath();
		exePath.remove_filename();
		auto lexer_sk = exePath;

		lexer_sk = lexer_sk / "lexer_sk";
		if (!std::filesystem::is_directory(lexer_sk))
			throw NanoLexerException("Bad install, missing directory lexer_sk " + lexer_sk.string());

		auto cpp = lexer_sk / language;
		if (!std::filesystem::is_directory(cpp))
			throw NanoLexerException("Missing directory lexer_sk/" + language);

		auto outputDir = exePath / outputPath;
		std::error_code ec;
		std::filesystem::create_directories(outputDir, ec);
		if (ec)
			throw NanoLexerException("Cannot create output directory " + outputDir.string() + ": " + ec.message());

		for (auto& file : std::filesystem::directory_iterator(cpp))
		{
			auto str = readFile(file.path());
			for (const auto& pair : variables)
			{
				std::size_t n = 0;
				while ((n = str.find(pair.first, n)) != std::string::npos)
				{
					str.replace(n, pair.first.size(), pair.second);
					n += pair.second.size();	// the inserted text is not searched again
				}
			}

			auto filename = lexerName + file.path().filename().string();
			writeFile(outputDir / filename, str);
		}
		std::cout << "Lexer " << lexerName << " generated." << std::endl;
	}

	std::string LexerGenerator::getDebugString()
	{
		return debugString;
	}

	void LexerGenerator::addPublicMembers(const std::string& code)
	{
		publicMembers = code;
	}
	void LexerGenerator::addProtectedMembers(const std::string& code)
	{
		protectedMembers = code;
	}
	void LexerGenerator::addPrivateMembers(const std::string& code)
	{
		privateMembers = code;
	}
	void LexerGenerator::addPrologue(const std::string& code)
	{
		prologue = code;
	}
	void LexerGenerator::addMembers(const std::string& code)
	{
		members = code;
	}
	void LexerGenerator::addStateMembers(const std::string& code)
	{
		stateMembers = code;
	}
	void LexerGenerator::setKeywordsTable(bool on)
	{
		keywordsTable = on;
	}
	void LexerGenerator::setLocations(bool on)
	{
		locations = on;
	}
	void LexerGenerator::setUnknownRecovery(UnknownRecovery recovery)
	{
		unknownRecovery = recovery;
	}
	void LexerGenerator::addOnCreate(const std::string& code)
	{
		onCreate = code;
	}
	void LexerGenerator::addOnStartLex(const std::string& code)
	{
		onStartLex = code;
	}
	void LexerGenerator::addOnCurrentContextFailure(const std::string& code)
	{
		if (isCurrentContextDuplicate)
			return;	// the duplicate is already reported, and must not change the context declared first
		contextName2contextFailure.emplace(std::get<0>(currentContext), code);
	}

	void LexerGenerator::addDefaultMainContextOnMatch(const std::string& code)
	{
		defaultOnMatch = code;
		hasDefaultOnMatch = true;
	}

	void LexerGenerator::setReturnType(const std::string& type)
	{
		returnType = type;
	}

	void LexerGenerator::addOnEof(const std::string& code)
	{
		if (isCurrentContextDuplicate)
			return;	// the duplicate is already reported, and must not change the context declared first
		if (std::get<0>(currentContext) != mainContextName)
		{
			addErrorMessage("End of input action (addOnEof()) only allowed in the main context, not in context '" + std::get<0>(currentContext) + "'");
			return;
		}
		onEof = code;
		hasOnEofCode = true;
	}

	void LexerGenerator::addOnUnknown(const std::string& code)
	{
		if (isCurrentContextDuplicate)
			return;	// the duplicate is already reported, and must not change the context declared first
		if (std::get<0>(currentContext) != mainContextName)
		{
			addErrorMessage("Unknown text action (addOnUnknown()) only allowed in the main context, use addOnCurrentContextFailure() in context '" + std::get<0>(currentContext) + "'");
			return;
		}
		onUnknown = code;
		hasOnUnknownCode = true;
	}

	///////////////////////////////////////////////////////// private methods ////////////////////////////////////////////////////

	void LexerGenerator::closeContext()
	{
		// the duplicate is already reported: its rules are dropped so that each context name is built once
		if (isCurrentContextDuplicate)
			std::get<1>(currentContext).clear();
		else
			contextsData.emplace_back(std::move(currentContext));
		isCurrentContextDuplicate = false;
	}

	LexerGenerator::Expression* LexerGenerator::add2CurrentContext(const std::string& name, const std::string& expr)
	{
		auto e = getExpression(name);
		if (e)
		{
			std::string msg = "Duplicate expression '";
			msg += name;
			msg += "' in context '";
			msg += std::get<0>(currentContext);
			msg += "'";
			addErrorMessage(msg);
		}
		std::get<1>(currentContext).emplace_back(name, Expression(name, expr, *this));
		return &std::get<1>(currentContext).back().second;
	}

	///////////////////////////////////////////////////////// NanoLexerException ////////////////////////////////////////////////////

	NanoLexerException::NanoLexerException(const std::vector<std::string>& messages_) :messages{ messages_ } {}
	NanoLexerException::NanoLexerException(const std::string& message) : messages{ message } {}
}
