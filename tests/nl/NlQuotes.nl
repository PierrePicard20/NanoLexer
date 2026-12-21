%name NlQuotes
L           [0-9]
%%
"a*"            %name star_text
"a\"b"          %name quote_text
"\x41"          %name hex_a
"\x411"         %name hex_a_one
"\u{4E2D}"      %name zhong
"\n"            %name newline
"\t"            %name tab
"\\d"           %name backslash_d
x"{L}"          %name macro_text
"[:digit:]"     %name posix_text
"a{2}"          %name count_text
["]             %name quote_char    { return getAcceptedLexeme(); }
[a"b]           %name a_quote_b
"$"             %name dollar
"^"             %name caret
[ ]+                                {}
