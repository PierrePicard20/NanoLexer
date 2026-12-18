%{
// Misuses of accept(), reported by asserts in Debug: Lexeme::eof_, and a call from a pushed-context action.
%}
%%
\/\*        %push Comment
[a-z]+      %name word      { if (getMatchString() == "eof") accept(Lexeme::eof_); return getAcceptedLexeme(); }
%context Comment
[a-z]                       { accept(Lexeme::word_); }
\*\/        %pop
