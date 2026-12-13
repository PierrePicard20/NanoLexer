%{
#include <string>
#include <vector>
%}
%state {
    int line = 1, row = 1;
    int nbCharToSubstract = 0;  // length of the lexeme up to the end of its last new line, already counted by line
    int failures = 0;
    std::vector<std::string> comments;  // whole comments, as seen by the action of the pushing rule
}
%%
\n|(\r\n)                   { line++; row = 1; nbCharToSubstract = 0; return getAcceptedLexeme(); }
\/\*         %push Comment   { comments.push_back(std::string(getMatchString())); row += getMatchLength() - nbCharToSubstract; nbCharToSubstract = 0; return getAcceptedLexeme(); }

%context Comment
\n|(\r\n)                   { line++; row = 1; nbCharToSubstract = getMatchLength(); }
[^\*\r\n]+
\*+[^\*\/\r\n]
\*+\/       %pop
<<UNKNOWN>>                 { failures++; }
%%
    int getLine() const { return current.line; }
    int getRow() const { return current.row; }
    int getFailures() const { return current.failures; }
    const std::vector<std::string>& getComments() const { return current.comments; }
