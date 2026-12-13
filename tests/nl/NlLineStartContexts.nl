%{
#include <string>
%}
%state {
    std::string log;    // "name:text|" for each action run in a pushed context, 'text' being the lexeme up to the end of the match
    void note(const char* name) { log += std::string(name) + ":" + std::string(getMatchString()) + "|"; }
}
%%
"/*"                %push Comment   %name comment
\{                  %push Keep      %name keep
\[\n?               %push Only      %name only
<\n?                %push Loop      %name loop
\(                  %push Star      %name star
^>                  %push Star      %name quote
[a-z]+              %name word
\n                  %name new_line

%context Comment
^\*                                 { note("star"); }
^!$                                 { note("bang_line"); }
^=+/[a-z]                           { note("heading"); }
^\[\n?              %push Only      { note("pushed"); }
^\.                 %pop            { note("dot"); }
"*/"                %pop
[a-z]+
[^a-z]

%context Keep
^a/b+                               { note("a"); }
^\-(xy)*z                           { note("loop"); }
[a-c]+                              { note("letters"); }
[\-xyz\n]
\}                  %pop

%context Only
^x                                  { note("x"); }
^\n
^\]                 %pop
<<UNKNOWN>>                         { note("fail"); }

%context Loop
^(ab)*c             %pop            { note("loop"); }

%context Star
x*                                  { note("x"); }
\)                  %pop
%%
    const std::string& getLog() const { return current.log; }
