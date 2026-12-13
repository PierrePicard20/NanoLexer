%%
if
while       %name loop
"else"
for         %name for       { return getAcceptedLexeme(); }
[a-z]+      %name word
[0-9]+
\/\*         %push Comment   %name comment
\"          %name string    %push String    { return getAcceptedLexeme(); }
[ ]+                        {}

%context Comment
\*\/        %pop
[^\*]+
\*

%context String
\"          %pop
[^\"]+
