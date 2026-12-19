%state {
    bool eof = false;   // hides the lexer constant eof in the actions, not in the generated code
}
%%
[a-z]+      %name word
\u{0}       %name nul
