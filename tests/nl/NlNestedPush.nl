%{
#include <string>
#include <vector>
%}
%state {
    std::vector<std::string> strings;  // text of the lexeme up to the end of each string, as seen by the pushing rule of the comment context
    int closed = 0;                    // comments closed, counted by the %pop rule of the comment context
}
%%
\/\*         %push Comment
[a-z ]+

%context Comment
\"          %push String    { strings.push_back(std::string(getMatchString())); }
[^\*\"]+
\*+[^\*\/\"]
\*+\/       %pop            { closed++; }

%context String
[^\"\n]+
\"          %pop
%%
    const std::vector<std::string>& getStrings() const { return current.strings; }
    int getClosed() const { return current.closed; }
