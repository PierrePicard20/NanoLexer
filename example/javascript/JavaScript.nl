%name JavaScript
%locations
%keywords_table
%lexeme regex
%{
// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0

// A subset of JavaScript. Only the lexeme before a '/' tells whether it is a division (a / b) or starts a regular
// expression (x = /b/): the actions keep track of it in the lexer state.
%}
%state {
    bool regexAllowed = true;   // a '/' here starts a regular expression: the previous lexeme does not end an operand

    // The actions of the lexemes that end an operand.
    Lexeme operand() { regexAllowed = false; return getAcceptedLexeme(); }

    // Reads a regular expression whose '/' is matched, up to its flags. Returns false, having read up to the end of the
    // line, if it is not closed.
    bool readRegex()
    {
        bool inClass = false;   // a '/' between brackets does not close it
        for (int c = get(); c != eof && c != '\n'; c = get())
        {
            if (c == '\\')
            {
                c = get();
                if (c == eof || c == '\n')
                    return false;
            }
            else if (c == '[')
                inClass = true;
            else if (c == ']')
                inClass = false;
            else if (c == '/' && !inClass)
            {
                for (c = get(); c >= 'a' && c <= 'z'; c = get())
                    ;
                if (c != eof)
                    unget();    // the character after the flags; at the end of the input, nothing was read
                return true;
            }
        }
        return false;
    }
}
Digits      [0-9]+
Exponent    [eE][\+\-]?{Digits}
%%
const
else
for
function
if
let
new
return
typeof
var
while
true        { return operand(); }
false       { return operand(); }
null        { return operand(); }
this        { return operand(); }

[\p{ID_Start}$_][\p{ID_Continue}$]*                     %name identifier    { return operand(); }
0[xX][0-9a-fA-F]+                                       %name hex_number    { return operand(); }
({Digits}(\.[0-9]*)?|\.{Digits}){Exponent}?             %name number        { return operand(); }
\"([^"\\\n]|\\(.|\n))*\"|'([^'\\\n]|\\(.|\n))*'         %name text          { return operand(); }
`           %push Template                              %name template      { return operand(); }
[\)\]\}]                                                %name closing       { return operand(); }

[\(\{\[]                                                %name opening
[;\,\.:\?~]|"=>"|"..."                                  %name punctuation
"="{1,3}|"!"|"!="{1,2}|[<>]=?|[\+\-\*%&\|\^]=?|"&&"|"||" %name operator
\/=?        %name division  {
                if (regexAllowed)
                {
                    less(1);            // "/=" may start a regular expression too: only the '/' is sure
                    if (readRegex())
                    {
                        accept(Lexeme::regex_);
                        return operand();
                    }
                    less(1);            // not closed: a division after all
                }
                regexAllowed = true;
                return getAcceptedLexeme();
            }

[\t\v\f\n\u{FEFF}\p{Zs}]+       {}
"//".*                          {}
"/*"        %push Comment       {}

%default    { regexAllowed = true; return getAcceptedLexeme(); }

%context Comment
"*/"        %pop
[^\*]+
\*

%context Template
`           %pop
"${"        %push Substitution
[^`\\$]+
\\(.|\n)
\$

%context Substitution
\}          %pop
\{          %push Substitution
`           %push Template
\"([^"\\\n]|\\.)*\"|'([^'\\\n]|\\.)*'
[^\{\}`"']
