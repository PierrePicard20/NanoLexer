%state {
    unsigned int cut = 0;   // when not 0, a line end alone is shortened to this length
}
%%
[0-9]+\.\.          %name bound     { less(getMatchLength() - 2); return getAcceptedLexeme(); }
[0-9]+\.[0-9]*      %name number
[0-9]+              %name integer
\.\.                %name dots
=+                  %name equals    { less(getMatchLength()); return getAcceptedLexeme(); }
\++                 %name plus      { less(getMatchLength() + 1); return getAcceptedLexeme(); }
\-                  %name minus     { less(0); return getAcceptedLexeme(); }
[a-z\r]+\n          %name line      { less(getMatchLength() - 1); return getAcceptedLexeme(); }
#[a-z]+/;           %name tag       { less(1); return getAcceptedLexeme(); }
[a-z]+              %name word
;                   %name semicolon
\r                  %name cr
\n                  %name new_line  { if (cut) less(cut); return getAcceptedLexeme(); }
%%
    void cutLineEnds(unsigned int length) { current.cut = length; }
