%state {
    int letters = 0;    // letters read by Comment
}
%%
\/\*        %push Comment   { less(3); return getAcceptedLexeme(); }
\*\/        %name close
[a-z]+      %name word

%context Comment
[a-z]                       { letters++; }
!                           { less(1); }
\*\/        %pop
%%
    int getLetters() const { return current.letters; }
