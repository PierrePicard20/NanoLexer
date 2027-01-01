%name Json
%locations
%{
// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// The type returned by lex(), declared before the lexer class.
enum class JsonKind { openBrace, closeBrace, openBracket, closeBracket, colon, comma, string, number, true_, false_, null, end, error };

struct JsonToken
{
    JsonKind kind;
    std::string text;
};
%}
%state {
    // A function for the actions.
    JsonToken token(JsonKind kind) const { return JsonToken{ kind, std::string(getMatchString()) }; }
}
Integer     0|[1-9][0-9]*
Fraction    \.[0-9]+
Exponent    [eE][\+\-]?[0-9]+
Hex         [0-9a-fA-F]
%%
%type JsonToken
"{"         { return token(JsonKind::openBrace); }
"}"         { return token(JsonKind::closeBrace); }
"["         { return token(JsonKind::openBracket); }
"]"         { return token(JsonKind::closeBracket); }
":"         { return token(JsonKind::colon); }
","         { return token(JsonKind::comma); }
true        { return token(JsonKind::true_); }
false       { return token(JsonKind::false_); }
null        { return token(JsonKind::null); }
\-?{Integer}{Fraction}?{Exponent}?   { return token(JsonKind::number); }

\"          %push String    { return token(JsonKind::string); }

[ \t\r\n]+

<<EOF>>     { return JsonToken{ JsonKind::end, "" }; }
<<UNKNOWN>> { return token(JsonKind::error); }

%context String
\"          %pop
[^"\\\x00-\x1F]+
\\["\\/bfnrt]
\\u{Hex}{4}
