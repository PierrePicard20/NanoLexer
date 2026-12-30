%{
// 1,2kg;    quantity: digits separated by commas, then a unit ended by ";"
// The only rule of the main context: after a ",", its automaton is back in its initial state, inside the match.
%}
%%
[0-9](\,[0-9])*     %push Unit      %name quantity

%context Unit
[a-z\,]
;                   %pop
