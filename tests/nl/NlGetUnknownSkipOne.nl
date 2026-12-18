%recovery char
%%
abcd        %name abcd
y           %name y
[ ]+                        {}
<<UNKNOWN>>                 {
                                // the unknown text runs up to the next space
                                int c;
                                while ((c = get()) != Traits::eof() && c != ' ') {}
                                if (c == ' ')
                                    unget();
                                return getAcceptedLexeme();
                            }
