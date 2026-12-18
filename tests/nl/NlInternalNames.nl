%{
// Description code using names that were internal names of the generated lexer before they got the _nl_ prefix
// (ADR 0002): it must compile and behave as written.
%}
%state {
    int c = 0;          // parts of comments: named like the character variable of the context methods
    int strings = 0;    // strings closed (a member named get would collide with get() of the lexer API)
    int Comment = 0;    // comments closed: named like the context Comment, whose method had its name
    int lexer = 0;      // labels reached in an action
    int start = 0;      // words: named like the iterator on the beginning of the lexeme
}
%%
[a-z]+                          { start++; return getAcceptedLexeme(); }
[ \n]+                          {}
\/\*         %push Comment
\"          %push get

%context Comment
[^\*]+                          { c++; }
\*+[^\*\/]                      { c++; }
\*+\/       %pop                { Comment++; }

%context get
[^\"]+                          { goto state0; state0: lexer++; }
\"          %pop                { strings++; goto fail; fail: lexer++; }
%%
    int getParts() const { return current.c; }
    int getStrings() const { return current.strings; }
    int getComments() const { return current.Comment; }
    int getLabels() const { return current.lexer; }
    int getWords() const { return current.start; }
