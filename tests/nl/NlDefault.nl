%name NlDefault
%%
[a-z]+
[0-9]+          { return getAcceptedLexeme(); }
" "             {}
%default        { if (getMatchString() != "skip") return getAcceptedLexeme(); }
