%{
// Pushed contexts where a longer match may fail after a shorter one is complete: in "(1.a)", "1." looks like the
// beginning of the range "1..5", but only "1" is a match.
//   (1..5)         group: digits, ranges, letters... and what follows, pushed inside it
//   x'4f'          hex: a hexadecimal string
//   <!a>           tag, beside the longer "<!--"
//   [1..2]         bounds: rules r/s, and a pop rule "]" beside the longer "]]>"
//   {\n--a}        notes: rules with the anchor '^', and a failure action
//   #1,2           list: after a ',', the automaton is back in its initial state, inside the match
//   &1.            sentence: ended by a full stop
#include <string>
%}
%state {
    std::string matches;    // the matches of the pushed contexts, in order: "digit(1) dot(.)"
    int noted = 1;          // end of the last one in the lexeme, which starts with one character pushing the context

    // Called by the actions: adds the text matched since the previous call. Enough for one pushed context per input.
    // Beware: a match ended by the next character without rollback, as "1" in "(1a)", would show it: "digit(1a)".
    void note(const char* rule)
    {
        if (!matches.empty())
            matches += " ";
        matches += std::string(rule) + "(" + std::string(getMatchString().substr(noted)) + ")";
        noted = getMatchLength();
    }
}
%%
\(              %push Group     %name group
\[              %push Bounds    %name bounds
\{              %push Notes     %name notes
#               %push List      %name list
&               %push Sentence  %name sentence
x'              %push Hex       %name hex
[a-z]                           %name letter
'                               %name quote
[\.\,\)\]]                     %name punctuation

%context Group
[0-9]                           { note("digit"); }
[0-9]\.\.[0-9]                  { note("range"); }
[0-9]\.$                        { note("last_item"); }
[0-9]→[0-9]                     { note("mapping"); }
[0-9]\n[0-9]                    { note("two_lines"); }
\.                              { note("dot"); }
→                               { note("arrow"); }
\n                              { note("line_end"); }
[a-z]                           { note("letter"); }
'                               { note("quote"); }
x'              %push Hex       { note("hex"); }
<               %push Tag       { note("tag"); }
"<!--"                          { note("comment"); }
\-                              { note("minus"); }
\-?\$[0-9]                      { note("price"); }
\)              %pop

%context Hex
[0-9a-f]
'               %pop

%context Tag
[a-z!]
>               %pop

%context Bounds
[0-9]+/\.\.                     { note("bound"); }
[0-9]+\.\.\.!                   { note("open_range"); }
\.                              { note("dot"); }
@/[a-z]+                        { note("at"); }
@[a-z]+:[a-z]                   { note("qualified"); }
:                               { note("colon"); }
[a-z]                           { note("letter"); }
"]]>"                           { note("section_end"); }
\]              %pop

%context Notes
^\-                             { note("bullet"); }
^\-\-\-                         { note("separator"); }
\-                              { note("dash"); }
\n                              { note("line_end"); }
[a-z]                           { note("letter"); }
\}              %pop
<<UNKNOWN>>                     { note("failure"); }

%context List
[0-9](\,[0-9])* %pop

%context Sentence
[0-9]                           { note("digit"); }
[0-9]\.\.[0-9]                  { note("range"); }
\.              %pop            { note("full_stop"); }
%%
    const std::string& getMatches() const { return current.matches; }
