%{
#include <string>
%}
%state {
    std::string log;    // "name:text|" for each action run in a pushed context, 'text' being the lexeme up to the end of the match
    void note(const char* name) { log += std::string(name) + ":" + std::string(getMatchString()) + "|"; }
}
%%
\{                  %push Block     %name block
<+/[a-z]            %push Tag       %name tag
>/=+                %push Equals    %name equals
\(                  %push Odd       %name odd
\[                  %push Once      %name once
[a-z0-9]+           %name word
;                   %name semicolon
\-+                 %name dashes
=                   %name equal
\?                  %name question

%context Block
[0-9]+/\.\.                         { note("bound"); }
\.\.                                { note("dots"); }
[0-9]+
\.
a/b+                                { note("a"); }
b                                   { note("b"); }
[c-z]+
@+/[a-z]            %push Tag       { note("tag"); }
\*/=+               %push Equals    { note("equals"); }
\}/;                %pop            { note("close"); }
~/\-+                %pop            { note("tilde"); }
\}\}                %pop

%context Tag
[a-z]+                              { note("name"); }
>                   %pop            { note("end"); }

%context Equals
=                   %pop            { note("equal"); }

%context Odd
a/(aa)*             %pop

%context Once
a/b+                %pop            { note("once"); }
c/d+                %push Equals
<<UNKNOWN>>                         { note("fail"); }
%%
    const std::string& getLog() const { return current.log; }
