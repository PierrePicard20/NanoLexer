%{
// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: GPL-3.0-or-later
#include "shared.h"
#include "tokens.h"
#include "UnicodeProperties.h"
#include <cstring>

// the parser is pure: the scanner, which keeps its own global state, hands the token values to it
#define YY_DECL int yylex(YYSTYPE* yylval_param, ParseContext& ctx)
#define yylval (*yylval_param)

// run before the action of every token
#define YY_USER_ACTION ctx.readLength += yyleng;

/* Work around an incompatibility in flex (at least versions
2.5.31 through 2.5.33): it generates code that does
not conform to C89. See Debian bug 333231
<http://bugs.debian.org/cgi-bin/bugreport.cgi?bug=333231>. */
# undef yywrap
# define yywrap() 1

#define isatty _isatty
#define fileno _fileno

#define register

int rowPosition;
int prevRowPosition;
int quoteRowPosition;	// of the '"' opening the current quoted string
static int bracketDepth;	// number of '[' not closed yet

void addParsingErrorMessage(ParseContext& ctx, const std::string& msg);

// Reports an error at the current token; returns the character value given to the parser in its place, which goes on.
static int scanError(ParseContext& ctx, const std::string& msg)
{
	addParsingErrorMessage(ctx, msg + " at row " + std::to_string(prevRowPosition));
	return 0xFFFD;
}

// A \p or \P that is not followed by a name between braces: 'text' is "\p", "\p{ }", or "\p{name" without its '}'.
static const RegularExpression::Set* propertySyntaxError(ParseContext& ctx, const char* text)
{
	const std::string escape(text, 2);
	if (text[2] == '{' && !strchr(text, '}'))
		scanError(ctx, "Unterminated Unicode property class ('}' expected after '" + escape + "{')");
	else
		scanError(ctx, "Invalid Unicode property class (" + escape + "{...} expected)");
	return RegularExpression::EmptySet::get();
}

// A class escape (\d, \w, \s, \p{...} and their complements) between quotes, where it has no meaning: an error.
static int classEscapeError(ParseContext& ctx, const char* text)
{
	const std::string escape(text);
	return scanError(ctx, "Class escape '" + escape + "' between quotes (write '\\" + escape + "' for the text, or move the class out of the quotes)");
}

// The set of a Unicode property class \p{...} or \P{...}; after an error, a set that matches nothing.
static const RegularExpression::Set* propertyClassOf(ParseContext& ctx, const char* text, int length)
{
	const std::string name(text + 3, length - 4);	// between the braces
	if (name.find_first_not_of(" \t\n\v\f\r") == std::string::npos)
		return propertySyntaxError(ctx, text);
	auto [set, error] = RegularExpression::findUnicodeProperty(name, ctx.arena);
	if (!set)
	{
		scanError(ctx, error);
		return RegularExpression::EmptySet::get();
	}
	return (text[1] == 'P') ? set->reverse(ctx.arena) : set;
}

// The value of a hex digit.
static int hexDigit(char h)
{
	return ((h >= '0' && h <= '9') ? h - '0' : (h >= 'a' && h <= 'f') ? 10 + h - 'a' : 10 + h - 'A');
}

// The code point of the escape \u{...} or \x{...}: 1 to 6 hex digits, at most 10FFFF.
static int codePointOf(ParseContext& ctx, const char* text, int length)
{
	const char* digits = text + 3;	// after "\u{"
	const int count = length - 4;	// without the final '}'
	long value = 0;
	for (int i = 0; i < count && value <= 0x10FFFF; i++)
	{
		value = value * 16 + hexDigit(digits[i]);
	}
	if (count > 6 || value > 0x10FFFF)
		return scanError(ctx, "Invalid code point escape (1 to 6 hex digits, at most 10FFFF)");
	return (int)value;
}

// The value of the two hex digits of the escape \xHH.
static int hexValueOf(const char* digits)
{
	return hexDigit(digits[0]) * 16 + hexDigit(digits[1]);
}

// The code point of an octal escape: 'digits' are its 1 to 3 octal digits, at most 377.
static int octalValueOf(ParseContext& ctx, const char* digits)
{
	int value = 0;
	for (; *digits; digits++)
	{
		value = value * 8 + (*digits - '0');
	}
	if (value > 0xFF)
		return scanError(ctx, "Invalid octal escape (at most \\377)");
	return value;
}

// The code point of a well-formed UTF-8 sequence of 2 to 4 bytes.
static int decodeUtf8(const char* text)
{
	const unsigned char* s = reinterpret_cast<const unsigned char*>(text);
	if (s[0] < 0xE0)
		return ((s[0] & 0x1F) << 6) | (s[1] & 0x3F);
	if (s[0] < 0xF0)
		return ((s[0] & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
	return ((s[0] & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
}
%}

%option 8bit

/* QUOTED: between quotes, where every character stands for itself but the escapes; CLASS: between brackets, where '"'
   is an ordinary character. The rules without start condition apply in INITIAL and CLASS, not between quotes. */
%x QUOTED
%s CLASS

SpecialCharacter    \.|\(|\)|\[|\]|\-|\+|\*|\{|\}|\\|\?|\^|\||,|\/

/* a well-formed UTF-8 sequence of 2 to 4 bytes: no overlong form, no surrogate, at most 10FFFF */
Utf8Char            [\xC2-\xDF][\x80-\xBF]|\xE0[\xA0-\xBF][\x80-\xBF]|[\xE1-\xEC\xEE\xEF][\x80-\xBF][\x80-\xBF]|\xED[\x80-\x9F][\x80-\xBF]|\xF0[\x90-\xBF][\x80-\xBF][\x80-\xBF]|[\xF1-\xF3][\x80-\xBF][\x80-\xBF][\x80-\xBF]|\xF4[\x80-\x8F][\x80-\xBF][\x80-\xBF]

%%

[0-9]				{prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return _INT_DIGIT_;}
[a-fA-F]			{prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return _HEXA_LETTER_;}
<INITIAL,CLASS,QUOTED>\\n			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\n'; return _NEW_LINE_;}
<INITIAL,CLASS,QUOTED>\\t			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\t'; return _TAB_;}
<INITIAL,CLASS,QUOTED>\\v			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\v'; return _VTAB_;}
<INITIAL,CLASS,QUOTED>\\b			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\b'; return _BSPACE_;}
<INITIAL,CLASS,QUOTED>\\r			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\r'; return _CRET_;}
<INITIAL,CLASS,QUOTED>\\f			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\f'; return _FFEED_;}
<INITIAL,CLASS,QUOTED>\\a			{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\a'; return _BEEP_;}
\[:alpha:\]			{prevRowPosition = rowPosition;rowPosition++; return _ALPHA_;}
\[:alnum:\]			{prevRowPosition = rowPosition;rowPosition++; return _ALNUM_;}
\[:lower:\]			{prevRowPosition = rowPosition;rowPosition++; return _LOWER_;}
\[:upper:\]			{prevRowPosition = rowPosition;rowPosition++; return _UPPER_;}
(\[:digit:\])|(\\d)	{prevRowPosition = rowPosition;rowPosition++; return _DIGIT_;}
\[:xdigit:\]		{prevRowPosition = rowPosition;rowPosition++; return _XDIGIT_;}
(\[:space:\])|(\\s)	{prevRowPosition = rowPosition;rowPosition++; return _SPACE_;}
\[:blank:\]			{prevRowPosition = rowPosition;rowPosition++; return _BLANK_;}
\[:cntrl:\]			{prevRowPosition = rowPosition;rowPosition++; return _CNTRL_;}
\[:print:\]			{prevRowPosition = rowPosition;rowPosition++; return _PRINT_;}
\[:graph:\]			{prevRowPosition = rowPosition;rowPosition++; return _GRAPH_;}
\[:punct:\]			{prevRowPosition = rowPosition;rowPosition++; return _PUNCT_;}
<CLASS>\[:\^?[a-zA-Z]+:\]	{prevRowPosition = rowPosition;rowPosition++; scanError(ctx, std::string("Unknown POSIX class '") + yytext + "'"); yylval.set = RegularExpression::EmptySet::get(); return _PROPERTY_;	/* not a nested class */}
<QUOTED>\\([dswDSW]|[pP](\{[^{}"\\]*\}?)?)	{prevRowPosition = rowPosition;rowPosition++; yylval.character = classEscapeError(ctx, yytext); return _CHAR_;}
\\x						{prevRowPosition = rowPosition;rowPosition++; return _PREFIX_;}
<QUOTED>\\x[0-9a-fA-F]{2}		{prevRowPosition = rowPosition;rowPosition++; yylval.character = hexValueOf(yytext + 2); return _CHAR_;	/* a digit between quotes is a character: \xHH is one token */}
<QUOTED>\\x					{prevRowPosition = rowPosition;rowPosition++; yylval.character = scanError(ctx, "Invalid hexadecimal escape (\\xHH expected)"); return _CHAR_;}
<INITIAL,CLASS,QUOTED>\\[ux]\{[0-9a-fA-F]+\}	{prevRowPosition = rowPosition;rowPosition++; yylval.character = codePointOf(ctx, yytext, yyleng); return _CHAR_;}
<INITIAL,CLASS,QUOTED>\\u					{prevRowPosition = rowPosition;rowPosition++; yylval.character = scanError(ctx, "Invalid code point escape (\\u{...} expected)"); return _CHAR_;}
<INITIAL,CLASS,QUOTED>\\[0-7]{1,3}			{prevRowPosition = rowPosition;rowPosition++; yylval.character = octalValueOf(ctx, yytext + 1); return _CHAR_;	/* before the generic escape \X, which matches \0 too */}
\\S					{prevRowPosition = rowPosition;rowPosition++; return _NOT_SPACE_;}
\\D					{prevRowPosition = rowPosition;rowPosition++; return _NOT_DIGIT_;}
\\w					{prevRowPosition = rowPosition;rowPosition++; return _WORD_;}
\\W					{prevRowPosition = rowPosition;rowPosition++; return _NOT_WORD_;}
\\[pP]\{[^{}]*\}		{prevRowPosition = rowPosition;rowPosition++; yylval.set = propertyClassOf(ctx, yytext, yyleng); return _PROPERTY_;}
\\[pP](\{[^{}\]]*)?		{prevRowPosition = rowPosition;rowPosition++; yylval.set = propertySyntaxError(ctx, yytext); return _PROPERTY_;	/* bare, or unterminated */}
<CLASS>\]						{prevRowPosition = rowPosition;rowPosition++; if (--bracketDepth == 0) BEGIN(INITIAL); return ']';}
<CLASS>\[						{prevRowPosition = rowPosition;rowPosition++; bracketDepth++; return '[';	/* a nested class */}
<CLASS>"--"						{prevRowPosition = rowPosition;rowPosition+=yyleng; return _DIFFERENCE_;}
<CLASS>"&&"						{prevRowPosition = rowPosition;rowPosition+=yyleng; return _INTERSECTION_;}
<CLASS>\"						{prevRowPosition = rowPosition;rowPosition++; yylval.character = '"'; return _CHAR_;}
<INITIAL>"(?i:"					{prevRowPosition = rowPosition;rowPosition+=yyleng; return _CASE_INSENSITIVE_;}
<INITIAL>\[						{prevRowPosition = rowPosition;rowPosition++; bracketDepth = 1; BEGIN(CLASS); return '[';}
{SpecialCharacter}		        {prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return yytext[0];}
\$								{prevRowPosition = rowPosition;rowPosition++; yylval.character = '$'; return (ctx.readLength == ctx.length)?_LINE_END_:_CHAR_;	/* the anchor: only the last character */}
\"								{quoteRowPosition = rowPosition; rowPosition++; BEGIN(QUOTED);}
<QUOTED>\"						{rowPosition++; BEGIN(INITIAL);}
<QUOTED><<EOF>>					{addParsingErrorMessage(ctx, "Unterminated quoted string at row " + std::to_string(quoteRowPosition)); BEGIN(INITIAL); yyterminate();}
<INITIAL,CLASS,QUOTED>{Utf8Char}				{prevRowPosition = rowPosition;rowPosition++; yylval.character = decodeUtf8(yytext); return _CHAR_;}
<INITIAL,CLASS,QUOTED>\\{Utf8Char}				{prevRowPosition = rowPosition;rowPosition++; yylval.character = decodeUtf8(yytext + 1); return _CHAR_;}
<INITIAL,CLASS,QUOTED>\\?[\x80-\xFF][\x80-\xBF]*	{prevRowPosition = rowPosition;rowPosition++; yylval.character = scanError(ctx, "Invalid UTF-8"); return _CHAR_;}
<INITIAL,CLASS,QUOTED>[^\\]|(\\.)				{prevRowPosition = rowPosition;rowPosition++; yylval.character = (yytext[0]=='\\')?yytext[1]:yytext[0]; return _CHAR_;}
\{[a-zA-Z_][a-zA-Z0-9_\-]*\}	{prevRowPosition = rowPosition;rowPosition+=yyleng; ctx.macroName = yytext+1; ctx.macroName.pop_back(); return _MACRO_;	/* no macro has a '-' in its name: accepted to report an unknown macro, clearer than a syntax error */}

%%

void initLexer()
{
	BEGIN(INITIAL);
	prevRowPosition = 1;
	rowPosition = 1;
	quoteRowPosition = 1;
	bracketDepth = 0;
}

int getPreviousLexerPosition()
{
	return prevRowPosition;
}
