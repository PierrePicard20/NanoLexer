%{
#include "shared.h"
#include "tokens.h"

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
bool verbatim;

void addParsingErrorMessage(ParseContext& ctx, const std::string& msg);

// Reports an error at the current token; returns the character value given to the parser in its place, which goes on.
static int scanError(ParseContext& ctx, const char* msg)
{
	addParsingErrorMessage(ctx, std::string(msg) + " at row " + std::to_string(prevRowPosition));
	return 0xFFFD;
}

// The code point of the escape \u{...} or \x{...}: 1 to 6 hex digits, at most 10FFFF.
static int codePointOf(ParseContext& ctx, const char* text, int length)
{
	const char* digits = text + 3;	// after "\u{"
	const int count = length - 4;	// without the final '}'
	long value = 0;
	for (int i = 0; i < count && value <= 0x10FFFF; i++)
	{
		const char h = digits[i];
		value = value * 16 + ((h >= '0' && h <= '9') ? h - '0' : (h >= 'a' && h <= 'f') ? 10 + h - 'a' : 10 + h - 'A');
	}
	if (count > 6 || value > 0x10FFFF)
		return scanError(ctx, "Invalid code point escape (1 to 6 hex digits, at most 10FFFF)");
	return (int)value;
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

SpecialCharacter    \.|\(|\)|\[|\]|\-|\+|\*|\{|\}|\\|\?|\^|\||,|\/

/* a well-formed UTF-8 sequence of 2 to 4 bytes: no overlong form, no surrogate, at most 10FFFF */
Utf8Char            [\xC2-\xDF][\x80-\xBF]|\xE0[\xA0-\xBF][\x80-\xBF]|[\xE1-\xEC\xEE\xEF][\x80-\xBF][\x80-\xBF]|\xED[\x80-\x9F][\x80-\xBF]|\xF0[\x90-\xBF][\x80-\xBF][\x80-\xBF]|[\xF1-\xF3][\x80-\xBF][\x80-\xBF][\x80-\xBF]|\xF4[\x80-\x8F][\x80-\xBF][\x80-\xBF]

%%

[0-9]				{prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return _INT_DIGIT_;}
[a-fA-F]			{prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return _HEXA_LETTER_;}
\\n					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\n'; return _NEW_LINE_;}
\\t					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\t'; return _TAB_;}
\\v					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\v'; return _VTAB_;}
\\b					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\b'; return _BSPACE_;}
\\r					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\r'; return _CRET_;}
\\f					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\f'; return _FFEED_;}
\\a					{prevRowPosition = rowPosition;rowPosition++; yylval.character = '\a'; return _BEEP_;}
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
\\x					{prevRowPosition = rowPosition;rowPosition++; return _PREFIX_;}
\\[ux]\{[0-9a-fA-F]+\}	{prevRowPosition = rowPosition;rowPosition++; yylval.character = codePointOf(ctx, yytext, yyleng); return _CHAR_;}
\\u					{prevRowPosition = rowPosition;rowPosition++; yylval.character = scanError(ctx, "Invalid code point escape (\\u{...} expected)"); return _CHAR_;}
\\S					{prevRowPosition = rowPosition;rowPosition++; return _NOT_SPACE_;}
\\D					{prevRowPosition = rowPosition;rowPosition++; return _NOT_DIGIT_;}
\\w					{prevRowPosition = rowPosition;rowPosition++; return _WORD_;}
\\W					{prevRowPosition = rowPosition;rowPosition++; return _NOT_WORD_;}
{SpecialCharacter}		        {prevRowPosition = rowPosition;rowPosition++; yylval.character = yytext[0]; return verbatim?_CHAR_:yytext[0];}
\$								{prevRowPosition = rowPosition;rowPosition++; yylval.character = '$'; return (!verbatim && ctx.readLength == ctx.length)?_LINE_END_:_CHAR_;	/* the anchor: only the last character */}
\"								{rowPosition++; verbatim = !verbatim;}
{Utf8Char}						{prevRowPosition = rowPosition;rowPosition++; yylval.character = decodeUtf8(yytext); return _CHAR_;}
\\{Utf8Char}					{prevRowPosition = rowPosition;rowPosition++; yylval.character = decodeUtf8(yytext + 1); return _CHAR_;}
\\?[\x80-\xFF][\x80-\xBF]*			{prevRowPosition = rowPosition;rowPosition++; yylval.character = scanError(ctx, "Invalid UTF-8"); return _CHAR_;}
[^\\]|(\\.)						{prevRowPosition = rowPosition;rowPosition++; yylval.character = (yytext[0]=='\\')?yytext[1]:yytext[0]; return _CHAR_;}
\{[a-zA-Z][a-zA-Z_\-]*\}		{prevRowPosition = rowPosition;rowPosition+=yyleng; ctx.macroName = yytext+1; ctx.macroName.pop_back(); return _MACRO_;}

%%

void initLexer()
{
	verbatim = false;
	prevRowPosition = 1;
	rowPosition = 1;
}

int getPreviousLexerPosition()
{
	return prevRowPosition;
}
