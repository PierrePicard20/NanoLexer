%{
#include <string>
%}
%state {
    std::string log;    // "name:text|" for each action run in a pushed context, 'text' being the lexeme up to the end of the match
    void note(const char* name) { log += std::string(name) + ":" + std::string(getMatchString()) + "|"; }
}
%%
"//"                %push Comment   %name comment
\{                  %push Block     %name block
<a                  %name tag
<a$                 %push NewLine   %name tag_at_end
>$                  %push NewLine   %name close_at_end
[a-z]+              %name word
\n                  %name new_line

%context Comment
[^\n]+$             %pop            { note("text"); }

%context Block
[a-z]+$                             { note("last"); }
[a-z]+                              { note("word"); }
\n                                  { note("newline"); }
=x\n                                { note("with_newline"); }
=x$                                 { note("anchor_after"); }
#(a\n?)$            %pop            { note("optional"); }
!$                  %push NewLine   { note("push"); }
[^a-z\n=#!\}]                       { note("other"); }
\}                  %pop

%context NewLine
\n                  %pop            { note("read"); }
<<UNKNOWN>>                         { note("fail"); }
%%
    const std::string& getLog() const { return current.log; }
