%{
// What the actions of a pushed context see: getMatchString() and getMatchLength() go from the beginning of the whole
// lexeme to the end of the match of the rule, never further, even if the lexer had to read one more character to know
// that the match was complete.
//   "ab\n"         string: characters and escapes. "\x" is an escape, and the beginning of the longer "\x4"
//   {ab            lines: a context with a rule anchored at the beginning of a line
//   -c}
//   (12.a)         group: a context with a rollback, as "12." looks like the beginning of the range "12..15"
#include <string>
#include <vector>
%}
%state {
    // What an action sees when it runs.
    struct Seen
    {
        std::string                 rule;
        std::basic_string<CharT>    matchString;
        int                         matchLength;
    };
    std::vector<Seen> seen;     // by each action of a pushed context, in order
    void see(const char* rule) { seen.push_back({ rule, std::basic_string<CharT>(getMatchString()), getMatchLength() }); }
}
%%
\"              %push String    %name string
\{              %push Lines     %name lines
\(              %push Group     %name group

%context String
\"              %pop
[^"\\]+                         { see("characters"); }
\\.                             { see("escape"); }
\\x[0-9]                        { see("hex_escape"); }

%context Lines
^\-                             { see("bullet"); }
[a-z]+                          { see("word"); }
\n                              { see("line_end"); }
\}              %pop

%context Group
[0-9]+                          { see("number"); }
[0-9]+\.\.[0-9]+                { see("range"); }
\.                              { see("dot"); }
→                               { see("arrow"); }
[a-z]+                          { see("word"); }
\)              %pop
%%
    const auto& getSeen() const { return current.seen; }
