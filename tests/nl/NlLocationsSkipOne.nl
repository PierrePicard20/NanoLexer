%recovery char
%locations
%%
[a-z]+                          %name word
"<->"                           %name arrow
"/*"            %push Comment   %name comment
[ \t\n]+                        {}

%context Comment
[^\*]
\*
\*\/            %pop
