%{
// accept() in a main-context action, without %type: a JavaScript regular expression literal, read by the action of
// the rule \/, is reported as the declared lexeme regex_; a division stays slash_.
%}
%lexeme regex
%state {
    bool regexAllowed = true;   // a '/' here starts a regular expression: no operand before it
}
%%
[a-z]+      %name id        { regexAllowed = false; return getAcceptedLexeme(); }
[=;]        %name op        { regexAllowed = true; return getAcceptedLexeme(); }
\/          %name slash     {
                                if (regexAllowed)
                                {
                                    // reads up to the closing '/', stopping at a line end
                                    for (int c = get(); c != Traits::eof() && c != '\n'; c = get())
                                    {
                                        if (c == '/')
                                        {
                                            regexAllowed = false;
                                            accept(Lexeme::regex_);
                                            return getAcceptedLexeme();
                                        }
                                    }
                                    less(1);
                                }
                                regexAllowed = true;
                                return getAcceptedLexeme();
                            }
[ \t\n]+                    {}
