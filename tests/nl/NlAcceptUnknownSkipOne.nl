%recovery char
%{
// As NlAcceptUnknown, with the recovery SkipOneChar.
// accept() in the unknown action: a digit, matched by no rule, is reclassified as the declared lexeme digit_.
// accept(Lexeme::unknown_) in the action of '#' makes it unknown text, without running the unknown action.
%}
%lexeme digit
%state {
    int unknownActions = 0;
}
%%
abcd        %name abcd
[ ]+                        {}
#                           { accept(Lexeme::unknown_); return getAcceptedLexeme(); }
<<UNKNOWN>>                 {
                                unknownActions++;
                                if (getMatchString()[0] >= '0' && getMatchString()[0] <= '9')
                                    accept(Lexeme::digit_);
                                return getAcceptedLexeme();
                            }
%%
    int getUnknownActions() const { return current.unknownActions; }
