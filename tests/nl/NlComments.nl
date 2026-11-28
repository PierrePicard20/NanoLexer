%{
#include <string>
#include <vector>
%}
%%
\n|(\r\n)                   { line++; row = 1; nbCharToSubstract = 0; return accepted; }
/\*         %push Comment   { comments.push_back(getMatchString()); row += getMatchLength() - nbCharToSubstract; nbCharToSubstract = 0; return accepted; }
%default                    { row += getMatchLength() - nbCharToSubstract; nbCharToSubstract = 0; return accepted; }

%context Comment
\n|(\r\n)                   { line++; row = 1; nbCharToSubstract = getMatchLength(); }
[^\*\r\n]+
\*+[^\*\/\r\n]
\*+\/       %pop
<<UNKNOWN>>                 { failures++; }
%%
    int line = 1, row = 1;
    int nbCharToSubstract = 0;  // length of the lexeme up to the end of its last new line, already counted by line
    int failures = 0;
    std::vector<std::string> comments;  // whole comments, as seen by the action of the pushing rule
