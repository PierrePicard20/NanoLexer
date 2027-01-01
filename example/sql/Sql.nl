%name Sql
%keywords_table
%{
// SPDX-FileCopyrightText: 2021-2027 Pierre Picard
// SPDX-License-Identifier: MIT-0
%}
Digits      [0-9]+
%%
(?i:select)
(?i:distinct)
(?i:from)
(?i:where)
(?i:and)
(?i:or)
(?i:not)
(?i:in)
(?i:is)
(?i:null)
(?i:like)
(?i:between)
(?i:join)
(?i:left)
(?i:on)
(?i:as)
(?i:group)
(?i:order)
(?i:by)
(?i:limit)
(?i:asc)
(?i:desc)

\p{XID_Start}[\p{XID_Continue}$]*       %name identifier
\"([^"]|\"\")+\"                        %name quoted_identifier
'([^']|'')*'                            %name text
{Digits}(\.{Digits})?                   %name number
"<="|">="|"<>"|[=<>\+\-\*/%]            %name operator
[\(\)\,\.;]                             %name punctuation

[ \t\r\n]+                              {}
"--".*                                  {}
"/*"    %push Comment                   {}

%context Comment
"*/"    %pop
"/*"    %push Comment
[^\*/]+
[\*/]
