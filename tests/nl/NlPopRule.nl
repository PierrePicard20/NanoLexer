%{
// Pop rules whose match may go on ("[a-z]+"): only the character after the match tells that it is complete.
//   $user              variable
//   "Hello $user"      string, which pushes Variable too
//   #0042              code: zeros, then the number that pops
//   <<< ... ===        block, closed by a line starting with any number of '='
#include <string>
%}
%state {
    std::string seenByPop;      // the lexeme as the action of the last pop rule sees it
}
%%
\$          %push Variable  %name variable
\"          %push String    %name string
#           %push Code      %name code
"<<<"       %push Block     %name block
[a-z]+                      %name word
[0-9]+                      %name number
;                           %name semicolon
\n                          %name new_line

%context Variable
[a-z]+      %pop            { seenByPop = getMatchString(); }

%context String
[^$"]+
\$          %push Variable
\"          %pop

%context Code
0/[0-9]+
[1-9][0-9]* %pop

%context Block
^=+         %pop            { seenByPop = getMatchString(); }
[^=]
=
%%
    const std::string& getSeenByPop() const { return current.seenByPop; }
