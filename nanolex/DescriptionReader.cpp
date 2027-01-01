// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later

#include "DescriptionReader.h"
#include <algorithm>
#include <climits>
#include <filesystem>
#include <map>
#include <set>

namespace NanoLexer
{
	namespace
	{
		struct Line
		{
			int number;
			std::string text;
		};

		// A piece of text and its offset in the text containing it.
		struct TextAt
		{
			std::size_t offset;
			std::string text;
		};

		struct Macro
		{
			int line;
			std::string name;
			std::string regex;
		};

		struct Rule
		{
			int line;
			std::string pattern;
			bool hasAction;
			std::string action;	// code between the braces of the action
			std::string pushedContext;	// %push argument, empty without %push
			bool pop;	// %pop
			std::string lexemeName;	// %name argument, empty without %name: the library generates the name
			bool duplicate = false;	// its name is already used in its context: not added to the generator
		};

		// The main context (first one, without name nor line) or a %context section.
		struct Context
		{
			int line;
			std::string name;
			bool valid;	// false for a faulty %context declaration
			std::vector<Rule> rules;
			int unknownLine;
			std::string unknownAction;	// <<UNKNOWN>> action, the failure code of a %context section
		};

		// A name of a %lexeme line.
		struct DeclaredLexeme
		{
			int line;
			std::string name;
			bool valid = true;	// false when its name is taken by a main-context rule: not added to the generator
		};

		struct LocatedError
		{
			int line;	// 0 when the error has no line
			std::string message;
		};

		bool isBlank(char c)
		{
			return c == ' ' || c == '\t';
		}

		bool isBlankLine(const std::string& line)
		{
			return std::all_of(line.begin(), line.end(), isBlank);
		}

		std::string trim(const std::string& str)
		{
			auto begin = std::find_if_not(str.begin(), str.end(), isBlank);
			auto end = std::find_if_not(str.rbegin(), str.rend(), isBlank).base();
			return (begin < end) ? std::string(begin, end) : std::string();
		}

		// True for a line made of 'delimiter' at column 0, possibly followed by blanks ("%%", "%{", "%}").
		bool isDelimiterLine(const std::string& line, const char* delimiter)
		{
			return line.compare(0, 2, delimiter) == 0 && isBlankLine(line.substr(2));
		}

		bool isSeparator(const std::string& line)
		{
			return isDelimiterLine(line, "%%");
		}

		bool isIdentifier(const std::string& str)
		{
			auto isAlpha = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
			auto isAlnum = [&](char c) { return isAlpha(c) || (c >= '0' && c <= '9'); };
			return !str.empty() && isAlpha(str[0]) && std::all_of(str.begin() + 1, str.end(), isAlnum);
		}

		std::vector<Line> splitLines(const std::string& text)
		{
			std::vector<Line> lines;
			std::size_t start = 0;
			for (int number = 1; start < text.size(); number++)
			{
				auto end = text.find('\n', start);
				if (end == std::string::npos)
					end = text.size();
				auto line = text.substr(start, end - start);
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				lines.push_back({ number, line });
				start = end + 1;
			}
			return lines;
		}

		// Splits a line into its first word and the rest, without surrounding blanks.
		std::pair<std::string, std::string> splitWord(const std::string& line)
		{
			auto end = std::find_if(line.begin(), line.end(), isBlank);
			return { std::string(line.begin(), end), trim(std::string(end, line.end())) };
		}

		// Position of the end of the pattern starting a rule line: as in Lex, the first blank that is not
		// escaped, quoted, inside brackets at any depth or between the braces of \p{...} or \P{...}. Inside brackets,
		// '"' is an ordinary character. A POSIX class ([:alnum:]) counts as any pair of brackets.
		std::size_t patternEnd(const std::string& line)
		{
			bool quoted = false;
			int bracketDepth = 0;
			for (std::size_t i = 0; i < line.size(); i++)
			{
				char c = line[i];
				if (c == '\\')
				{
					i++;
					if (!quoted && (line.compare(i, 2, "p{") == 0 || line.compare(i, 2, "P{") == 0))
					{
						auto close = line.find_first_of("{}", i + 2);
						// not terminated: the pattern goes up to the action or the end of the line, and the parser reports it
						if (close == std::string::npos)
							return line.size();
						if (line[close] == '}')
							i = close;
						else if (isBlank(line[close - 1]))
							return close;
					}
				}
				else if (c == '"' && bracketDepth == 0)
					quoted = !quoted;
				else if (quoted)
					continue;
				else if (c == '[')
					bracketDepth++;
				else if (c == ']' && bracketDepth > 0)
					bracketDepth--;
				else if (isBlank(c) && bracketDepth == 0)
					return i;
			}
			return line.size();
		}

		bool isIdentifierChar(char c)
		{
			return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
		}

		// Identifier or number token ending just before 'pos'.
		std::string tokenBefore(const std::string& text, std::size_t pos)
		{
			auto begin = pos;
			while (begin > 0 && (isIdentifierChar(text[begin - 1]) || text[begin - 1] == '.'))
				begin--;
			return text.substr(begin, pos - begin);
		}

		// Position of the '}' closing the action whose '{' is at 'open', or npos when the action is not terminated.
		// Braces inside C++ string literals (raw ones included), character literals and comments are ignored. An
		// ordinary string or character literal ends at the end of its line, so that a stray quote cannot hide the
		// rest of the file.
		std::size_t actionEnd(const std::string& text, std::size_t open)
		{
			int depth = 0;
			for (std::size_t i = open; i < text.size(); i++)
			{
				char c = text[i];
				if (c == '{')
					depth++;
				else if (c == '}')
				{
					if (--depth == 0)
						return i;
				}
				else if (c == '/' && i + 1 < text.size() && text[i + 1] == '/')
				{
					i = text.find('\n', i);
					if (i == std::string::npos)
						return i;
				}
				else if (c == '/' && i + 1 < text.size() && text[i + 1] == '*')
				{
					i = text.find("*/", i + 2);
					if (i == std::string::npos)
						return i;
					i++;
				}
				else if (c == '"' || c == '\'')
				{
					auto prefix = tokenBefore(text, i);
					if (c == '\'' && !prefix.empty() && prefix[0] >= '0' && prefix[0] <= '9')
						continue;	// digit separator, as in 1'000
					if (c == '"' && (prefix == "R" || prefix == "u8R" || prefix == "uR" || prefix == "UR" || prefix == "LR"))	// raw string R"delim( ... )delim"
					{
						auto paren = text.find('(', i + 1);
						if (paren == std::string::npos)
							return paren;
						auto closing = ")" + text.substr(i + 1, paren - i - 1) + "\"";
						i = text.find(closing, paren);
						if (i == std::string::npos)
							return i;
						i += closing.size() - 1;	// on the closing quote
						continue;
					}
					for (i++; i < text.size() && text[i] != c && text[i] != '\n'; i++)
						if (text[i] == '\\')
							i++;
				}
			}
			return std::string::npos;
		}

		// True when 'code' contains the whole word 'return'. Comments and string literals are not skipped.
		bool containsReturn(const std::string& code)
		{
			const std::string word = "return";
			for (auto pos = code.find(word); pos != std::string::npos; pos = code.find(word, pos + 1))
			{
				auto end = pos + word.size();
				if ((pos == 0 || !isIdentifierChar(code[pos - 1])) && (end == code.size() || !isIdentifierChar(code[end])))
					return true;
			}
			return false;
		}

		// Prefix of the internal names of the generated lexer (ADR 0002): description code is not expected to use it.
		const std::string internalPrefix = "_nl_";

		// First occurrence of each distinct identifier starting with internalPrefix in 'code' (the prefix not preceded by
		// an identifier character), sorted by position. Comments and string literals are not skipped.
		std::vector<TextAt> findInternalNames(const std::string& code)
		{
			std::vector<TextAt> found;
			for (auto pos = code.find(internalPrefix); pos != std::string::npos; pos = code.find(internalPrefix, pos + 1))
			{
				if (pos > 0 && isIdentifierChar(code[pos - 1]))
					continue;
				auto end = pos + internalPrefix.size();
				while (end < code.size() && isIdentifierChar(code[end]))
					end++;
				auto name = code.substr(pos, end - pos);
				if (std::none_of(found.begin(), found.end(), [&](const TextAt& t) { return t.text == name; }))
					found.push_back({ pos, name });
			}
			return found;
		}

		// Regex errors of a rule end with " in expression '<internal name>'": the line identifies the rule better.
		std::string withoutExpressionName(const std::string& message)
		{
			auto pos = message.rfind(" in expression '");
			if (pos == std::string::npos || message.back() != '\'')
				return message;
			return message.substr(0, pos);
		}
	}

	std::string formatError(const std::string& fileName, int line, const std::string& message)
	{
		if (line > 0)
			return fileName + "(" + std::to_string(line) + "): " + message;
		return fileName + ": " + message;
	}

	Description readDescription(const std::string& text, const std::string& fileName)
	{
		enum class Section { definitions, rules, userCode };

		std::vector<LocatedError> errors;
		std::string lexerName = std::filesystem::path(fileName).stem().string();
		int nameLine = 0;
		std::vector<Macro> macros;
		std::vector<DeclaredLexeme> declaredLexemes;
		std::vector<Context> contexts{ { 0, "", true, {}, 0, "" } };	// main context first
		std::size_t current = 0;	// index of the context receiving the rules
		std::string prologue;	// content of the %{ ... %} blocks
		std::string userCode;
		std::size_t userCodeOffset = 0;	// offset of the user code section in 'joined'
		int defaultLine = 0;
		std::string defaultAction;
		int typeLine = 0;
		std::string returnType;
		int eofLine = 0;
		std::string eofAction;
		std::size_t eofContext = 0;	// context of the <<EOF>> action, only allowed in the main context
		std::vector<TextAt> stateBlocks;	// content of the %state blocks, at their offset in 'joined'
		int recoveryLine = 0;
		auto recovery = LexerGenerator::UnknownRecovery::SkipAttempt;
		int keywordsTableLine = 0;	// line of %keywords_table, 0 without it
		int locationsLine = 0;	// line of %locations, 0 without it

		// actions may span several lines: they are scanned in the whole text, its lines joined by '\n'
		auto lines = splitLines(text);
		std::string joined;
		std::vector<std::size_t> lineStarts;
		for (const auto& line : lines)
		{
			lineStarts.push_back(joined.size());
			joined += line.text + "\n";
		}

		// Reads the action whose '{' is at 'column' of line 'index' into 'code'. 'index' becomes the line of the
		// closing '}', or the last line when the action is not terminated.
		// 'what' names the block in the error messages ("action", "%state block").
		auto readBlock = [&](std::size_t& index, std::size_t column, std::string& code, const std::string& what) {
			auto open = lineStarts[index] + column;
			auto close = actionEnd(joined, open);
			if (close == std::string::npos)
			{
				errors.push_back({ lines[index].number, "unterminated " + what + ", missing '}'" });
				index = lines.size() - 1;
				return false;
			}
			code = joined.substr(open + 1, close - open - 1);
			index = std::upper_bound(lineStarts.begin(), lineStarts.end(), close) - lineStarts.begin() - 1;
			auto rest = trim(lines[index].text.substr(close + 1 - lineStarts[index]));
			if (!rest.empty())
			{
				errors.push_back({ lines[index].number, "unexpected text after the " + what + ": '" + rest + "'" });
				return false;
			}
			return true;
		};
		auto readAction = [&](std::size_t& index, std::size_t column, std::string& code) {
			return readBlock(index, column, code, "action");
		};

		// Reads the action of 'what', a directive declared at most once ("%default", "<<EOF>>"...), expected after
		// 'column' of line 'index'.
		auto readUniqueAction = [&](std::size_t& index, std::size_t column, const std::string& what, int& declaredLine, std::string& code) {
			auto number = lines[index].number;
			const auto& line = lines[index].text;
			auto brace = line.find_first_not_of(" \t", column);
			std::string action;
			if (brace == std::string::npos || line[brace] != '{')
				errors.push_back({ number, what + " expects an action '{ ... }'" });
			else if (readAction(index, brace, action))
			{
				if (declaredLine)
					errors.push_back({ number, "duplicate " + what + ", already declared at line " + std::to_string(declaredLine) });
				else
				{
					declaredLine = number;
					code = action;
				}
			}
		};

		auto section = Section::definitions;
		for (std::size_t index = 0; index < lines.size(); index++)
		{
			const auto& [number, line] = lines[index];
			if (section == Section::userCode)
			{
				if (userCode.empty())
					userCodeOffset = lineStarts[index];
				userCode += line + "\n";
				continue;
			}
			if (isSeparator(line))
			{
				section = (section == Section::definitions) ? Section::rules : Section::userCode;
				continue;
			}
			if (isBlankLine(line))
				continue;
			if (isBlank(line[0]))
			{
				errors.push_back({ number, (section == Section::definitions)
					? "unexpected indented line in the definitions section"
					: "unexpected indented line, a pattern must start at column 0" });
				continue;
			}
			if (section == Section::definitions && isDelimiterLine(line, "%{"))
			{
				auto close = index + 1;
				while (close < lines.size() && !isDelimiterLine(lines[close].text, "%}"))
					close++;
				if (close == lines.size())
					errors.push_back({ number, "unterminated '%{' block, missing '%}'" });
				for (auto i = index + 1; i < close; i++)
					prologue += lines[i].text + "\n";
				index = std::min(close, lines.size() - 1);
				continue;
			}
			if (line[0] == '%')
			{
				auto [directive, argument] = splitWord(line);
				if (section == Section::definitions && directive == "%name")
				{
					if (nameLine)
						errors.push_back({ number, "duplicate %name, already declared at line " + std::to_string(nameLine) });
					else if (argument.empty())
						errors.push_back({ number, "%name expects a lexer name" });
					else
					{
						lexerName = argument;
						nameLine = number;
					}
				}
				else if (section == Section::definitions && directive == "%state")
				{
					auto brace = line.find_first_not_of(" \t", directive.size());
					std::string code;
					if (brace == std::string::npos || line[brace] != '{')
						errors.push_back({ number, "%state expects a block '{ ... }'" });
					else
					{
						auto offset = lineStarts[index] + brace + 1;
						if (readBlock(index, brace, code, "%state block"))
							stateBlocks.push_back({ offset, code });
					}
				}
				else if (section == Section::definitions && directive == "%lexeme")
				{
					if (argument.empty())
						errors.push_back({ number, "%lexeme expects one or more lexeme names" });
					for (auto rest = argument; !rest.empty(); )
					{
						auto [name, next] = splitWord(rest);
						rest = next;
						auto previous = std::find_if(declaredLexemes.begin(), declaredLexemes.end(), [&](const DeclaredLexeme& d) { return d.name == name; });
						if (!isIdentifier(name))
							errors.push_back({ number, "invalid lexeme name '" + name + "'" });
						else if (LexerGenerator::isPredefinedLexemeName(name))
							errors.push_back({ number, "lexeme name '" + name + "' conflicts with the predefined lexeme '" + name + "_'" });
						else if (LexerGenerator::isPositionalName(name))
							errors.push_back({ number, "lexeme name '" + name + "' is reserved for generated names" });
						else if (previous != declaredLexemes.end())
							errors.push_back({ number, "duplicate lexeme '" + name + "', already declared at line " + std::to_string(previous->line) });
						else
							declaredLexemes.push_back({ number, name });
					}
				}
				else if (section == Section::definitions && directive == "%recovery")
				{
					if (recoveryLine)
						errors.push_back({ number, "duplicate %recovery, already declared at line " + std::to_string(recoveryLine) });
					else
					{
						recoveryLine = number;
						if (argument == "attempt")
							recovery = LexerGenerator::UnknownRecovery::SkipAttempt;
						else if (argument == "char")
							recovery = LexerGenerator::UnknownRecovery::SkipOneChar;
						else
							errors.push_back({ number, "invalid %recovery '" + argument + "', expected 'attempt' or 'char'" });
					}
				}
				else if (section == Section::definitions && directive == "%keywords_table")
				{
					if (keywordsTableLine)
						errors.push_back({ number, "duplicate %keywords_table, already declared at line " + std::to_string(keywordsTableLine) });
					else if (!argument.empty())
						errors.push_back({ number, "%keywords_table takes no argument" });
					else
						keywordsTableLine = number;
				}
				else if (section == Section::definitions && directive == "%locations")
				{
					if (locationsLine)
						errors.push_back({ number, "duplicate %locations, already declared at line " + std::to_string(locationsLine) });
					else if (!argument.empty())
						errors.push_back({ number, "%locations takes no argument" });
					else
						locationsLine = number;
				}
				else if (section == Section::rules && directive == "%default")
				{
					if (current)
						errors.push_back({ number, "%default only allowed in the main context, not in %context '" + contexts[current].name + "'" });
					readUniqueAction(index, directive.size(), directive, defaultLine, defaultAction);
				}
				else if (section == Section::rules && directive == "%context")
				{
					auto previous = std::find_if(contexts.begin(), contexts.end(), [&](const Context& c) { return c.valid && c.name == argument; });
					bool valid = false;
					if (argument.empty())
						errors.push_back({ number, "%context expects a context name" });
					else if (!isIdentifier(argument) || argument == "main_context")
						errors.push_back({ number, "invalid context name '" + argument + "'" });
					else if (previous != contexts.end())
						errors.push_back({ number, "duplicate %context '" + argument + "', already declared at line " + std::to_string(previous->line) });
					else
						valid = true;
					// even when invalid, the section receives the following rules, so that they are not checked as
					// rules of the previous context
					contexts.push_back({ number, argument, valid, {}, 0, "" });
					current = contexts.size() - 1;
				}
				else if (section == Section::rules && directive == "%type")
				{
					if (typeLine)
						errors.push_back({ number, "duplicate %type, already declared at line " + std::to_string(typeLine) });
					else if (argument.empty())
						errors.push_back({ number, "%type expects a type" });
					else
					{
						returnType = argument;
						typeLine = number;
					}
				}
				else
					errors.push_back({ number, "unknown directive '" + directive + "'" });
				continue;
			}
			if (section == Section::definitions)
			{
				auto [name, regex] = splitWord(line);
				if (regex.empty())
					errors.push_back({ number, "missing regular expression for macro '" + name + "'" });
				else
					macros.push_back({ number, name, regex });
			}
			else
			{
				auto end = patternEnd(line);
				auto pattern = line.substr(0, end);
				auto& context = contexts[current];
				if (pattern == "<<EOF>>")
				{
					readUniqueAction(index, end, pattern, eofLine, eofAction);
					if (eofLine == number)
						eofContext = current;
					continue;
				}
				if (pattern == "<<UNKNOWN>>")
				{
					// one per context: unknown text of the main context, failure of a %context section
					readUniqueAction(index, end, pattern, context.unknownLine, context.unknownAction);
					continue;
				}
				Rule rule{ number, pattern, false, "", "", false };
				auto restStart = line.find_first_not_of(" \t", end);
				// optional commands, between the pattern and the action, in any order, each at most once
				bool failed = false;
				while (!failed && restStart != std::string::npos && line[restStart] == '%')
				{
					auto wordEnd = [&](std::size_t start) { return std::size_t(std::find_if(line.begin() + start, line.end(), isBlank) - line.begin()); };
					auto commandEnd = wordEnd(restStart);
					auto command = line.substr(restStart, commandEnd - restStart);
					restStart = line.find_first_not_of(" \t", commandEnd);
					// reads the argument of the command into 'argument'
					auto readArgument = [&](const std::string& what, std::string& argument) {
						if (restStart == std::string::npos || line[restStart] == '{' || line[restStart] == '%')
						{
							errors.push_back({ number, command + " expects " + what });
							failed = true;
							return;
						}
						auto argumentEnd = wordEnd(restStart);
						argument = line.substr(restStart, argumentEnd - restStart);
						restStart = line.find_first_not_of(" \t", argumentEnd);
					};
					bool repeated = false;
					if (command == "%pop")
					{
						repeated = rule.pop;
						rule.pop = true;
					}
					else if (command == "%push")
					{
						repeated = !rule.pushedContext.empty();
						readArgument("a context name", rule.pushedContext);
					}
					else if (command == "%name")
					{
						repeated = !rule.lexemeName.empty();
						readArgument("a lexeme name", rule.lexemeName);
					}
					else
					{
						errors.push_back({ number, "unknown command '" + command + "', expected %name, %push or %pop" });
						failed = true;
					}
					if (repeated && !failed)
					{
						errors.push_back({ number, "duplicate " + command + " on the rule" });
						failed = true;
					}
				}
				if (failed)
					continue;
				if (rule.pop && !rule.pushedContext.empty())
				{
					errors.push_back({ number, "%push and %pop on the same rule" });
					continue;
				}
				if (!rule.lexemeName.empty())
				{
					std::string error;
					if (current)
						error = "%name only allowed on a rule of the main context, not in %context '" + context.name + "'";
					else if (!isIdentifier(rule.lexemeName))
						error = "invalid lexeme name '" + rule.lexemeName + "'";
					else if (LexerGenerator::isPredefinedLexemeName(rule.lexemeName))
						error = "lexeme name '" + rule.lexemeName + "' conflicts with the predefined lexeme '" + rule.lexemeName + "_'";
					else if (LexerGenerator::isPositionalName(rule.lexemeName))
						error = "lexeme name '" + rule.lexemeName + "' is reserved for generated names";
					if (!error.empty())
					{
						errors.push_back({ number, error });
						continue;
					}
				}
				if (restStart == std::string::npos)
					context.rules.push_back(rule);
				else if (line[restStart] == '{')
				{
					rule.hasAction = readAction(index, restStart, rule.action);
					if (rule.hasAction)
						context.rules.push_back(rule);
				}
				else
					errors.push_back({ number, "unexpected text after the pattern: '" + trim(line.substr(end)) + "'" });
			}
		}
		if (section == Section::definitions)
			errors.push_back({ 0, "missing '%%' between the definitions and rules sections" });
		else if (contexts[0].rules.empty() && errors.empty())
			errors.push_back({ 0, (contexts.size() > 1) ? "no rule in the main context" : "no rule in the rules section" });
		bool parsed = errors.empty();	// an empty context may come from a faulty rule
		std::vector<LocatedError> warnings;
		const std::string returnWarningSuffix = " contains 'return'; only main-context actions return a value";

		// Description code that uses an internal name of the generated lexer (prefix _nl_) warns: such a use stays
		// possible on purpose (e.g. _nl_get() to read ahead), but it is never needed.
		auto internalNameWarning = [](const std::string& name) { return "'" + name + "' uses the prefix '" + internalPrefix + "' reserved for the generated lexer"; };
		// an action warns at the line of its rule
		auto checkAction = [&](int line, const std::string& code) {
			for (const auto& name : findInternalNames(code))
				warnings.push_back({ line, internalNameWarning(name.text) });
		};
		// other code warns at the line of each name
		auto checkCode = [&](const TextAt& code) {
			for (const auto& name : findInternalNames(code.text))
			{
				auto index = std::upper_bound(lineStarts.begin(), lineStarts.end(), code.offset + name.offset) - lineStarts.begin() - 1;
				warnings.push_back({ lines[index].number, internalNameWarning(name.text) });
			}
		};
		if (defaultLine)
			checkAction(defaultLine, defaultAction);
		if (eofLine)
			checkAction(eofLine, eofAction);
		for (const auto& block : stateBlocks)
			checkCode(block);
		checkCode({ userCodeOffset, userCode });

		for (const auto& context : contexts)
		{
			bool isMain = !context.line;
			if (!isMain && context.unknownLine && containsReturn(context.unknownAction))
				warnings.push_back({ context.unknownLine, "<<UNKNOWN>> action of %context '" + context.name + "'" + returnWarningSuffix });
			if (context.unknownLine)
				checkAction(context.unknownLine, context.unknownAction);
			if (!isMain && context.valid && context.rules.empty() && parsed)
				errors.push_back({ context.line, "no rule in %context '" + context.name + "'" });
			// a %context returns to the rule that pushed it only through a %pop rule: without one, it can only fail
			if (!isMain && context.valid && !context.rules.empty() && parsed
				&& std::none_of(context.rules.begin(), context.rules.end(), [](const Rule& rule) { return rule.pop; }))
				errors.push_back({ context.line, "no %pop rule in %context '" + context.name + "'" });
			for (const auto& rule : context.rules)
			{
				if (rule.pop && isMain)
					errors.push_back({ rule.line, "%pop not allowed in the main context" });
				if (!rule.pushedContext.empty() && std::none_of(contexts.begin(), contexts.end(), [&](const Context& c) {
						return c.line && c.valid && c.name == rule.pushedContext; }))
					errors.push_back({ rule.line, "unknown context '" + rule.pushedContext + "' in %push" });
				if (!isMain && rule.hasAction && containsReturn(rule.action))
					warnings.push_back({ rule.line, "action on a rule of %context '" + context.name + "'" + returnWarningSuffix });
				if (rule.hasAction)
					checkAction(rule.line, rule.action);
			}
		}
		// A name is unique within a context: the %name of the rule, or the name the library generates for a pattern made
		// only of letters (typically a keyword). A rule whose name is taken is not added to the generator, which would
		// report it without the line of the first one.
		for (auto& context : contexts)
		{
			bool isMain = !context.line;
			std::map<std::string, int> nameLines;
			for (auto& rule : context.rules)
			{
				auto name = rule.lexemeName.empty() ? LexerGenerator::lettersOnlyName(rule.pattern) : rule.lexemeName;
				if (name.empty())
					continue;
				auto [previous, inserted] = nameLines.emplace(name, rule.line);
				if (inserted)
					continue;
				rule.duplicate = true;
				if (isMain)
					errors.push_back({ rule.line, "duplicate lexeme name '" + name + "', already used at line " + std::to_string(previous->second) });
				else
					errors.push_back({ rule.line, "duplicate rule '" + name + "' in %context '" + context.name + "', already used at line " + std::to_string(previous->second) });
			}
			// a declared lexeme is an element of the Lexeme enum, as the lexemes of the main-context rules
			if (isMain)
				for (auto& declared : declaredLexemes)
				{
					auto rule = nameLines.find(declared.name);
					if (rule == nameLines.end())
						continue;
					declared.valid = false;
					errors.push_back({ declared.line, "lexeme name '" + declared.name + "' already used by the rule at line " + std::to_string(rule->second) });
				}
		}
		if (typeLine && !eofLine)
			errors.push_back({ typeLine, "missing <<EOF>> action, required with %type to return a '" + returnType + "' at the end of the input" });
		if (!isIdentifier(lexerName))
			errors.push_back({ nameLine, "invalid lexer name '" + lexerName + "'" + (nameLine ? "" : ", use %name to set one") });

		// throwEarly: each faulty call throws, so its errors can be attributed to the line being processed
		auto generator = std::make_unique<LexerGenerator>(lexerName, true);
		std::map<std::pair<std::string, std::string>, int> ruleLines;
		std::set<std::string> macroNames;
		for (const auto& macro : macros)
		{
			if (!macroNames.insert(macro.name).second)
			{
				errors.push_back({ macro.line, "duplicate macro '" + macro.name + "'" });
				continue;
			}
			try
			{
				generator->addMacro(macro.regex, macro.name);
			}
			catch (const NanoLexerException& e)
			{
				for (const auto& message : e.getMessages())
					errors.push_back({ macro.line, message });
			}
		}
		// calls 'add' on the generator, attributing its errors to 'line'
		auto locate = [&](int line, auto add) {
			try
			{
				add();
			}
			catch (const NanoLexerException& e)
			{
				for (const auto& message : e.getMessages())
					errors.push_back({ line, withoutExpressionName(message) });
			}
		};
		for (const auto& declared : declaredLexemes)
			if (declared.valid)
				locate(declared.line, [&] { generator->declareLexeme(declared.name); });
		if (defaultLine)
			generator->addDefaultMainContextOnMatch(defaultAction);
		generator->setReturnType(returnType);
		// the contexts are filled in order: the end of input and unknown text actions apply to the current context
		for (std::size_t i = 0; i < contexts.size(); i++)
		{
			const auto& context = contexts[i];
			if (!context.valid)
				continue;	// already reported
			if (i)
				locate(context.line, [&] { generator->newContext(context.name); });
			for (const auto& rule : context.rules)
			{
				if (rule.duplicate)
					continue;	// already reported
				locate(rule.line, [&] {
					auto expression = generator->addExpression(rule.pattern, rule.lexemeName);
					if (!expression)
						return;
					ruleLines.emplace(std::pair(i ? context.name : "", expression->getName()), rule.line);
					if (!rule.pushedContext.empty())
						expression->setPushContext(rule.pushedContext);
					if (rule.pop)
						expression->setPopAction();
					if (rule.hasAction)
						expression->addOnMatchCode(rule.action);
				});
			}
			if (context.unknownLine)
				locate(context.unknownLine, [&] {
					if (i)
						generator->addOnCurrentContextFailure(context.unknownAction);
					else
						generator->addOnUnknown(context.unknownAction);
				});
			if (eofLine && eofContext == i)
				locate(eofLine, [&] { generator->addOnEof(eofAction); });	// error outside the main context
		}
		generator->addPrologue(prologue);
		std::string stateMembers;
		for (const auto& block : stateBlocks)
			stateMembers += block.text + "\n";
		generator->addStateMembers(stateMembers);
		generator->setUnknownRecovery(recovery);
		generator->setKeywordsTable(keywordsTableLine != 0);
		generator->setLocations(locationsLine != 0);
		if (userCode.find_first_not_of(" \t\n") != std::string::npos)
			generator->addMembers(userCode);

		// errors without line come last
		std::stable_sort(errors.begin(), errors.end(), [](const LocatedError& a, const LocatedError& b) {
			return (a.line ? a.line : INT_MAX) < (b.line ? b.line : INT_MAX);
		});

		Description description;
		description.ruleLines = std::move(ruleLines);
		for (const auto& error : errors)
			description.errors.push_back(formatError(fileName, error.line, error.message));
		// the <<UNKNOWN>> line of a context may be before or after its rules
		std::stable_sort(warnings.begin(), warnings.end(), [](const LocatedError& a, const LocatedError& b) { return a.line < b.line; });
		for (const auto& warning : warnings)
			description.warnings.push_back(formatError(fileName, warning.line, "warning: " + warning.message));
		if (description.errors.empty())
			description.generator = std::move(generator);
		return description;
	}
}
