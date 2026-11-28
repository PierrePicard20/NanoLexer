%{
#include <string>
#include <vector>
%}
%%
/\*         %push Comment
[a-z ]+

%context Comment
\"          %push String    { strings.push_back(getMatchString()); }
[^\*\"]+
\*+[^\*\/\"]
\*+\/       %pop            { closed++; }

%context String
[^\"\n]+
\"          %pop
%%
    std::vector<std::string> strings;  // text of the lexeme up to the end of each string, as seen by the pushing rule of Comment
    int closed = 0;                    // comments closed, counted by the %pop rule of Comment
