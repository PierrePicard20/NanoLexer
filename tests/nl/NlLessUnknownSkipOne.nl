%recovery char
%%
abcd        %name abcd
x           %name x
<<UNKNOWN>>                 { less(1); return getAcceptedLexeme(); }
