%{
// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
#include <memory>
#include <string>
#include <map>
#include <iostream>
#include <sstream>
#include <cassert>
#include <cstring>

#define NEW_LINE "\r\n"

//#define YYDEBUG 1
#if YYDEBUG
	#define TRACE_FILE_DEBUG "trace_bison.txt"
	FILE *traceFile=nullptr;
	#define stderr traceFile
#endif YYDEBUG

#include "../../NanoLexer/LexerTreeNode.h"
#include "../../NanoLexer/shared.h"
#include "../../NanoLexer/CaseFolding.h"

void initLexer();
int getPreviousLexerPosition();

void yyerror(ParseContext& ctx, const char*s);

int hexaDigit2int(char h);
RegularExpression::BaseLexerTreeNode* findMacro(ParseContext& ctx);
RegularExpression::BaseLexerTreeNode* createRangeMin(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int min);
RegularExpression::BaseLexerTreeNode* createRangeMinMax(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int min, int max);
RegularExpression::BaseLexerTreeNode* createRepeat(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int count);

void addParsingErrorMessage(ParseContext& ctx, const std::string& msg);

// records 'node' as the last node built (see ParseContext::lastNode) and returns it
RegularExpression::BaseLexerTreeNode* built(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* node);

// a mutable copy of a set, as explicit intervals, which a union inside brackets extends
RegularExpression::MultiInterval* charsetOf(ParseContext& ctx, const RegularExpression::Set* set);

// adds the characters of 'added' to 'set', and returns it
RegularExpression::MultiInterval* extend(RegularExpression::MultiInterval* set, const RegularExpression::MultiInterval* added);

// the set of a character or an interval written in the expression: with its case equivalents inside a group (?i:...)
RegularExpression::MultiInterval* writtenSet(ParseContext& ctx, const RegularExpression::Interval& interval);

// the text of an operator between classes: "--" or "&&"
std::string toString(RegularExpression::Set::Operation op);

// reports a character or an interval in the operand of 'op' that 'where' names
void addOperandError(ParseContext& ctx, const std::string& where, RegularExpression::Set::Operation op);

// reports an error at the last token read
void addErrorAtToken(ParseContext& ctx, const std::string& msg);
%}

%pure-parser
%parse-param {ParseContext& ctx}
%lex-param {ParseContext& ctx}

%token <character> _INT_DIGIT_
%token <character> _HEXA_LETTER_
%token <character> _CHAR_
%token _MACRO_
%token _PREFIX_
%token _CASE_INSENSITIVE_	/* (?i: */
%token _LINE_END_	/* a '$' ending the expression; any other one is a _CHAR_ */

// character sets
%token _ALPHA_
%token _ALNUM_
%token _LOWER_
%token _UPPER_
%token _DIGIT_
%token _XDIGIT_
%token _SPACE_
%token _BLANK_
%token _CNTRL_
%token _PRINT_
%token _GRAPH_
%token _PUNCT_
%token _NOT_SPACE_
%token _NOT_DIGIT_
%token _WORD_
%token _NOT_WORD_
%token <set> _PROPERTY_	/* \p{...} or \P{...}: its set, looked up by the scanner */

// operators between classes, inside brackets only
%token _DIFFERENCE_		/* -- */
%token _INTERSECTION_	/* && */

// special characters
%token <character> _NEW_LINE_
%token <character> _TAB_
%token <character> _VTAB_
%token <character> _BSPACE_
%token <character> _CRET_
%token <character> _FFEED_
%token <character> _BEEP_

// nodes and sets are allocated in the arena of ctx: the Bison stack holds raw pointers
%union {
    int character;
	int 	number;
	RegularExpression::BaseLexerTreeNode*	node;
	const RegularExpression::Set*			set;
	const RegularExpression::Interval*		interval;
	RegularExpression::MultiInterval*		charset;
	RegularExpression::Set::Operation		setOperation;
}

%{
int yylex(YYSTYPE* yylval_param, ParseContext& ctx);
%}

%type <character> hexa_digit
%type <character> char_literal
%type <number> integer
%type <node> alternation concatenation postfix atom
%type <interval> single_char set_char
%type <set> class_char
%type <charset> class_content interval class_operand class_union mixed_union set_operation left_operand
%type <setOperation> set_operator

%%

/* A rule may start with the anchor '^', which applies to all that follows. A macro may not. */
expression :
  anchorable
| '^'
    {
		if (!ctx.isRule)
		{
			yyerror(ctx, "syntax error");
			YYABORT;
		}
		ctx.atLineStart = true;
    }
      anchorable
;

/* A rule may have a trailing context, r/s, or end with the anchor '$': both bind looser than alternation. A macro may not. */
anchorable :
  alternation								{ ctx.lastNode = $1; }
| alternation '/'
    {
		if (!ctx.isRule)
		{
			yyerror(ctx, "syntax error");
			YYABORT;
		}
    }
                  alternation
    {
		ctx.lastNode = $1;
		ctx.trailingNode = $4;
    }
| alternation _LINE_END_
    {
		if (!ctx.isRule)
		{
			yyerror(ctx, "syntax error");
			YYABORT;
		}
		ctx.lastNode = $1;
		ctx.trailingNode = ctx.arena.make<RegularExpression::LineEndNode>(ctx.arena);
    }
;

/* From the loosest to the tightest: alternation, concatenation, postfix operators, atoms. */
alternation :
  alternation '|' concatenation
    {
		auto node2 = $3;
		auto node1 = $1;
        auto or_ = dynamic_cast<RegularExpression::OrNode*>(node1);
        if (!or_)
        {
            or_ = ctx.arena.make<RegularExpression::OrNode>(ctx.arena);
            or_->addChild(node1);
        }
        or_->addChild(node2);
		$$ = built(ctx, or_);
    }
|                     concatenation
;

concatenation :
  concatenation postfix
	{
		auto node2 = $2;
		auto node1 = $1;
		auto concat = dynamic_cast<RegularExpression::ConcatNode*>(node1);
		if (concat)
		{
			concat->addChild(node2);
		}
		else
		{
			concat = ctx.arena.make<RegularExpression::ConcatNode>(ctx.arena);
			concat->addChild(node1);
			concat->addChild(node2);
		}
		$$ = built(ctx, concat);
	}
|               postfix
;

postfix :
  atom
| postfix '?'
    {
		auto node = $1;
        auto or_ = ctx.arena.make<RegularExpression::OrNode>(ctx.arena);
        if (node)
            or_->addChild(node);
        or_->addChild(ctx.arena.make<RegularExpression::EmptyNode>(ctx.arena));
		$$ = built(ctx, or_);
    }
| postfix '*'
	{
		$$ = built(ctx, ctx.arena.make<RegularExpression::StarNode>(ctx.arena, $1));
	}
| postfix '+'
	{
		$$ = built(ctx, ctx.arena.make<RegularExpression::PlusNode>(ctx.arena, $1));
	}
| postfix '{' integer             '}' 		{ $$ = built(ctx, createRepeat(ctx, $1, $3)); }
| postfix '{' integer ',' integer '}' 		{ $$ = built(ctx, createRangeMinMax(ctx, $1, $3, $5)); }
| postfix '{' integer ','		  '}' 		{ $$ = built(ctx, createRangeMin(ctx, $1, $3)); }
;

atom :
  single_char
    {
		$$ = built(ctx, ctx.arena.make<RegularExpression::LeafNode>(ctx.arena, writtenSet(ctx, *$1), $1->getMin()));
	}
| class_char
    {
		$$ = built(ctx, ctx.arena.make<RegularExpression::LeafNode>(ctx.arena, $1));
	}
| '.'
    {
        auto except = ctx.arena.make<RegularExpression::ExceptNode>(ctx.arena);
        except->addException(RegularExpression::Interval('\n', '\n'));
		$$ = built(ctx, except);
    }
| '[' class_content ']'
    {
        auto range = ctx.arena.make<RegularExpression::RangeNode>(ctx.arena);
        for (const auto& interval : $2->getIntervals())
            range->addInterval(interval);
		$$ = built(ctx, range);
    }
| '[' '^' class_content ']'
    {
        auto range = ctx.arena.make<RegularExpression::ExceptNode>(ctx.arena);
        for (const auto& interval : $3->getIntervals())
            range->addException(interval);
		$$ = built(ctx, range);
    }
| '(' alternation ')'						{ $$ = $2; }
| _CASE_INSENSITIVE_						{ ctx.caseInsensitiveDepth++; }
      alternation ')'						{ ctx.caseInsensitiveDepth--; $$ = $3; }
| _MACRO_ 									{ $$ = built(ctx, findMacro(ctx)); }
;

hexa_digit:
  _INT_DIGIT_
| _HEXA_LETTER_
;

char_literal:
  _CHAR_
| _NEW_LINE_
| _TAB_
| _VTAB_
| _BSPACE_
| _CRET_
| _FFEED_
| _BEEP_
| hexa_digit
;

single_char:
  char_literal						{ $$ = ctx.arena.make<RegularExpression::Interval>($1,$1); }
| _PREFIX_ hexa_digit hexa_digit 	{ auto val = hexaDigit2int($2) * 16 + hexaDigit2int($3); $$ = ctx.arena.make<RegularExpression::Interval>(val, val); }
;

class_char:
  _NOT_SPACE_			{ $$ = RegularExpression::Set::getSpaceSet()->reverse(ctx.arena); }
| _NOT_DIGIT_			{ $$ = RegularExpression::Set::getDigitSet()->reverse(ctx.arena); }
| _WORD_  				{ $$ = RegularExpression::Set::getWordSet(); }
| _NOT_WORD_			{ $$ = RegularExpression::Set::getWordSet()->reverse(ctx.arena); }
| _ALPHA_ 				{ $$ = RegularExpression::Set::getAlphabeticSet(); }
| _ALNUM_ 				{ $$ = RegularExpression::Set::getAlphanumericSet(); }
| _LOWER_ 				{ $$ = RegularExpression::Set::getLowerSet(); }
| _UPPER_ 				{ $$ = RegularExpression::Set::getUpperSet(); }
| _DIGIT_ 				{ $$ = RegularExpression::Set::getDigitSet(); }
| _XDIGIT_ 				{ $$ = RegularExpression::Set::getHexaDigitSet(); }
| _SPACE_ 				{ $$ = RegularExpression::Set::getSpaceSet(); }
| _BLANK_ 				{ $$ = RegularExpression::Set::getBlankSet(); }
| _CNTRL_ 				{ $$ = RegularExpression::Set::getControlSet(); }
| _PRINT_ 				{ $$ = RegularExpression::Set::getPrintSet(); }
| _GRAPH_ 				{ $$ = RegularExpression::Set::getGraphSet(); }
| _PUNCT_ 				{ $$ = RegularExpression::Set::getPunctSet(); }
| _PROPERTY_
;

integer:
	integer _INT_DIGIT_ 	{ $$ = 10*$1 + $2-'0'; }
|	        _INT_DIGIT_  	{ $$ = $1-'0'; }
;

/* inside brackets, '/' is an ordinary character */
set_char :
  single_char
| '/'									{ $$ = ctx.arena.make<RegularExpression::Interval>('/', '/'); }
;

/* The content of a class: a union of elements, or a chain of operators, of the same precedence, applied from left to
   right. An operand is a class, never a character or an interval. The left operand may be a union of classes, a right
   operand may not: the meaning would depend on the precedence of the union. The rules ending with YYABORT report what is
   refused; their last symbol is the first one refused, so that the error is at its position. */
class_content :
  class_union
| mixed_union
| set_operation
| set_operator
	{
		const auto op = toString($1);
		addErrorAtToken(ctx, "Operand expected before '" + op + "' (write '\\" + op[0] + "' for the character)");
		YYABORT;
	}
| mixed_union set_operator
	{
		addOperandError(ctx, "in the left operand", $2);
		YYABORT;
	}
| left_operand set_operator set_char
	{
		addOperandError(ctx, "as the right operand", $2);
		YYABORT;
	}
| set_operation after_right_operand
	{
		addErrorAtToken(ctx, "Operator expected after the right operand of '--' or '&&' (put a union between brackets)");
		YYABORT;
	}
;

after_right_operand :
  set_char
| class_char
| '['
;

/* classes only */
class_union :
  class_operand
| class_union class_operand           { $$ = extend($1, $2); }
;

/* with at least one character or interval */
mixed_union :
  interval
| class_union interval                { $$ = extend($1, $2); }
| mixed_union interval                { $$ = extend($1, $2); }
| mixed_union class_operand           { $$ = extend($1, $2); }
;

set_operation :
  left_operand set_operator class_operand	{ $$ = charsetOf(ctx, RegularExpression::Set::combine($1, $3, $2, ctx.arena)); }
;

left_operand :
  class_union
| set_operation
;

set_operator :
  _DIFFERENCE_							{ $$ = RegularExpression::Set::Operation::Difference; }
| _INTERSECTION_						{ $$ = RegularExpression::Set::Operation::Intersection; }
;

class_operand :
  class_char							{ $$ = charsetOf(ctx, $1); }
| '[' class_content ']'						{ $$ = $2; }
| '[' '^' class_content ']'					{ $$ = charsetOf(ctx, $3->reverse(ctx.arena)); }
;

interval :
  set_char							{ $$ = writtenSet(ctx, *$1); }
| set_char '-' set_char				{ $$ = writtenSet(ctx, RegularExpression::Interval($1->getMin(), $3->getMin())); }
;

%%

RegularExpression::BaseLexerTreeNode* built(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* node)
{
	ctx.lastNode = node;
	return node;
}

RegularExpression::MultiInterval* charsetOf(ParseContext& ctx, const RegularExpression::Set* set)
{
	// a negated class (\S, \D, \W, \P{...}) stands for the same characters, as explicit intervals
	if (auto anti = dynamic_cast<const RegularExpression::MultiAntiInterval*>(set))
		return anti->toMultiInterval(ctx.arena);
	// the predefined classes are shared constants: a union extends a copy
	if (auto multiInterval = dynamic_cast<const RegularExpression::MultiInterval*>(set))
		return ctx.arena.make<RegularExpression::MultiInterval>(*multiInterval, ctx.arena);
	// \p{...}, \P{...} and the set operations give any set: a single interval (\p{ASCII}), every character (\p{Any})
	// or none (\P{Any})
	auto result = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
	if (auto interval = dynamic_cast<const RegularExpression::Interval*>(set))
		result->addInterval(*interval);
	else if (set == RegularExpression::WholeSet::get())
		result->addInterval(RegularExpression::Interval(0, RegularExpression::MAX_CHAR));
	else
		assert(set == RegularExpression::EmptySet::get());
	return result;
}

RegularExpression::MultiInterval* extend(RegularExpression::MultiInterval* set, const RegularExpression::MultiInterval* added)
{
	set->addInterval(added->getIntervals());
	return set;
}

RegularExpression::MultiInterval* writtenSet(ParseContext& ctx, const RegularExpression::Interval& interval)
{
	auto set = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
	set->addInterval(interval);
	if (ctx.caseInsensitiveDepth > 0)
		RegularExpression::addCaseEquivalents(*set, interval);
	return set;
}

std::string toString(RegularExpression::Set::Operation op)
{
	return (op == RegularExpression::Set::Operation::Difference) ? "--" : "&&";
}

void addOperandError(ParseContext& ctx, const std::string& where, RegularExpression::Set::Operation op)
{
	const auto text = toString(op);
	addErrorAtToken(ctx, "Character or interval " + where + " of '" + text + "' (put the operand between brackets: [[...]" + text + "[...]])");
}

int hexaDigit2int(char h)
{
    if ((h >= '0') && (h <= '9'))
        return h - '0';
    if ((h >= 'a') && (h <= 'f'))
        return 10 + h - 'a';
    if ((h >= 'A') && (h <= 'F'))
        return 10 + h - 'A';
    return -1;
}

RegularExpression::BaseLexerTreeNode* findMacro(ParseContext& ctx)
{
	RegularExpression::BaseLexerTreeNode* tree = nullptr;
	if (ctx.macros(ctx.macroName, ctx.caseInsensitiveDepth > 0, tree))
	{
		return tree->clone(ctx.arena);
	}
	else
	{
		std::string msg = "Unknown macro identifier '";
		msg += ctx.macroName;
		msg += "'";
		addParsingErrorMessage(ctx, msg);
		return RegularExpression::LeafNode::makeInvalid(ctx.arena);
	}
}

RegularExpression::BaseLexerTreeNode* createRangeMin(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int min)
{
	auto& arena = ctx.arena;
	if (expReg)
	{
		if (min == 0)
		{
			return arena.make<RegularExpression::StarNode>(arena, expReg);
		}
		else if (min == 1)
		{
			return arena.make<RegularExpression::PlusNode>(arena, expReg);
		}
		std::vector<RegularExpression::BaseLexerTreeNode*>  concatVector;
		for (auto i = 0; i < min-1; i++)
		{
			concatVector.push_back(expReg->clone(arena));
		}
		auto result = arena.make<RegularExpression::ConcatNode>(arena);
		result->addChild(arena.make<RegularExpression::ConcatNode>(arena, concatVector));
		result->addChild(arena.make<RegularExpression::PlusNode>(arena, expReg));
		return result;
	}
	return RegularExpression::LeafNode::makeInvalid(arena);
}

RegularExpression::BaseLexerTreeNode* createRangeMinMax(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int min, int max)
{
	auto& arena = ctx.arena;
	assert(expReg);
	if (expReg)
	{
		if (min > max)
		{
			addParsingErrorMessage(ctx, "Maximum occurence count must be greater than the minimum count");
		}
		else if (max < 1)
		{
			addParsingErrorMessage(ctx, "Maximum occurence count must be greater than 0");
		}
		else
		{
			std::vector<RegularExpression::BaseLexerTreeNode*>  concatVector;
			for (auto i = 0; i < min; i++)
			{
				concatVector.push_back(expReg->clone(arena));
			}

			auto baseConcat = arena.make<RegularExpression::ConcatNode>(arena, concatVector);
			concatVector.clear();
			std::vector<RegularExpression::BaseLexerTreeNode*>  orVector;

			orVector.push_back(arena.make<RegularExpression::EmptyNode>(arena));
			while (min != max)
			{
				for (auto i = 0; i < max - min; i++)
				{
					concatVector.push_back(expReg->clone(arena));
				}
				orVector.push_back(arena.make<RegularExpression::ConcatNode>(arena, concatVector));
				concatVector.clear();
				min++;
			}
			concatVector.push_back(baseConcat);
			concatVector.push_back(arena.make<RegularExpression::OrNode>(arena, orVector));
			return arena.make<RegularExpression::ConcatNode>(arena, concatVector);
		}
	}
	return RegularExpression::LeafNode::makeInvalid(arena);
}

RegularExpression::BaseLexerTreeNode* createRepeat(ParseContext& ctx, RegularExpression::BaseLexerTreeNode* expReg, int count)
{
	auto& arena = ctx.arena;
	if (expReg)
	{
		if (count < 1)
		{
			addParsingErrorMessage(ctx, "Invalid occurence count");
		}
		else if (count == 1)
		{
			return expReg;
		}
		else
		{
			count--;
			std::vector<RegularExpression::BaseLexerTreeNode*>  result;
			while (count)
			{
				result.push_back(expReg->clone(arena));
				count--;
			}
			result.push_back(expReg);
			return arena.make<RegularExpression::ConcatNode>(arena, result);
		}
	}
	return RegularExpression::LeafNode::makeInvalid(arena);
}

void yyerror(ParseContext& ctx, const char*s)
{
	addErrorAtToken(ctx, "syntax error");
}

void addErrorAtToken(ParseContext& ctx, const std::string& msg)
{
	addParsingErrorMessage(ctx, msg + " at row " + std::to_string(getPreviousLexerPosition()));
}

void addParsingErrorMessage(ParseContext& ctx, const std::string& msg)
{
	ctx.errorMessages.push_back(msg + ctx.postfixMsg);
}

//////////////////////////////////////////////////
// The section below is for parsing of strings

typedef struct yy_buffer_state * YY_BUFFER_STATE;
extern YY_BUFFER_STATE yy_scan_string(const char *);
extern void yy_delete_buffer(YY_BUFFER_STATE);

RegularExpression::BaseLexerTreeNode* parseString(const char *str, ParseContext& ctx)
{
	ctx.errorMessages.clear();
	ctx.lastNode = nullptr;
	ctx.trailingNode = nullptr;
	ctx.atLineStart = false;
	ctx.length = strlen(str);
	ctx.readLength = 0;
    initLexer();
    auto buffer = yy_scan_string(str);
#if YYDEBUG
	yydebug=1;
	traceFile = fopen( TRACE_FILE_DEBUG, "a" );
	fprintf(traceFile, "=+=+=+=+=+=+=+=+=+=+=+=+= START '%s' =+=+=+=+=+=+=+=+=+=+=+=+=" NEW_LINE, str);
#endif
    yyparse(ctx);
#if YYDEBUG
	yydebug=0;
	fprintf(traceFile, "=+=+=+=+=+=+=+=+=+=+=+=+= END =+=+=+=+=+=+=+=+=+=+=+=+=" NEW_LINE);
	fclose( traceFile );
#endif
	yy_delete_buffer(buffer);
	// a second '/' is found after the first trailing context has been parsed
	if (!ctx.errorMessages.empty())
		ctx.trailingNode = nullptr;
	// nothing has been built before the syntax error
	if (!ctx.lastNode)
		ctx.lastNode = RegularExpression::LeafNode::makeInvalid(ctx.arena);
    return ctx.lastNode;
}
