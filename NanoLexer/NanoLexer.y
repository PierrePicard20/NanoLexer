%{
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

// a mutable copy of a set of a character class, which l_charset extends
RegularExpression::MultiInterval* charsetOf(ParseContext& ctx, const RegularExpression::Set* set);
%}

%pure-parser
%parse-param {ParseContext& ctx}
%lex-param {ParseContext& ctx}

%token <character> _INT_DIGIT_
%token <character> _HEXA_LETTER_
%token <character> _CHAR_
%token _MACRO_
%token _PREFIX_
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
%type <charset> l_charset charset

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
		auto multiInterval = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
		multiInterval->addInterval(*$1);
		$$ = built(ctx, ctx.arena.make<RegularExpression::LeafNode>(ctx.arena, multiInterval));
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
| '[' l_charset ']'
    {
        auto range = ctx.arena.make<RegularExpression::RangeNode>(ctx.arena);
        for (const auto& interval : $2->getIntervals())
            range->addInterval(interval);
		$$ = built(ctx, range);
    }
| '[' '^' l_charset ']'
    {
        auto range = ctx.arena.make<RegularExpression::ExceptNode>(ctx.arena);
        for (const auto& interval : $3->getIntervals())
            range->addException(interval);
		$$ = built(ctx, range);
    }
| '(' alternation ')'						{ $$ = $2; }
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

l_charset :
  l_charset charset
	{
		$1->addInterval($2->getIntervals());
		$$ = $1;
	}
|           charset
;

charset :
  set_char
    {
		auto multiInterval = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
		multiInterval->addInterval(*$1);
		$$ = multiInterval;
	}
| class_char							{ $$ = charsetOf(ctx, $1); }
| set_char '-' set_char
	{
		auto multiInterval = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
		multiInterval->addInterval(RegularExpression::Interval($1->getMin(), $3->getMin()));
		$$ = multiInterval;
	}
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
	// the predefined classes are shared constants: l_charset extends a copy
	if (auto multiInterval = dynamic_cast<const RegularExpression::MultiInterval*>(set))
		return ctx.arena.make<RegularExpression::MultiInterval>(*multiInterval, ctx.arena);
	// \p{...} and \P{...} give any set: a single interval (\p{ASCII}), every character (\p{Any}) or none (\P{Any})
	auto result = ctx.arena.make<RegularExpression::MultiInterval>(ctx.arena);
	if (auto interval = dynamic_cast<const RegularExpression::Interval*>(set))
		result->addInterval(*interval);
	else if (set == RegularExpression::WholeSet::get())
		result->addInterval(RegularExpression::Interval(0, RegularExpression::MAX_CHAR));
	else
		assert(set == RegularExpression::EmptySet::get());
	return result;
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
	if (ctx.macros(ctx.macroName, tree))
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
	std::string msg = "syntax error at row ";
	msg += std::to_string(getPreviousLexerPosition());
	addParsingErrorMessage(ctx, msg);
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
