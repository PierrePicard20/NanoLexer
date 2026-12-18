%{
// get() and unget() in the action of a pushing rule, and their misuses.
%}
%state {
    bool getAtEnd = false;  // the eof action calls get()
}
%%
\<          %push Tag       {
                                // the tag "<...>" takes a '!' just after it
                                int c = get();
                                if (c != '!' && c != Traits::eof())
                                    unget();
                                return getAcceptedLexeme();
                            }
[a-z]+      %name word
\-          %name minus     { unget(); unget(); return getAcceptedLexeme(); }
\+          %name plus      { unget(); return getAcceptedLexeme(); }
<<EOF>>                     { if (getAtEnd) get(); return getAcceptedLexeme(); }

%context Tag
[a-z]+
[0-9]+                      { get(); }
\>          %pop
%%
    void callGetAtEnd() { current.getAtEnd = true; }
