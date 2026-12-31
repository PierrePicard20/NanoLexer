%locations
%{
#include <string>
%}
%state {
    // The locations seen by the actions, in order: "note 1:1-1:3" in the main context, "item 1:1" in a pushed one.
    std::string seen;
    Location created = getBeginLocation();      // when the lexer is created
    Location createdEnd = getEndLocation();
    std::string text(Location l) const { return std::to_string(l.line) + ":" + std::to_string(l.column); }
    void see(const char* action) { seen += std::string(action) + " " + text(getBeginLocation()) + "-" + text(getEndLocation()) + ";"; }
    void seeBegin(const char* action) { seen += std::string(action) + " " + text(getBeginLocation()) + ";"; }
}
%%
[0-9]+                          %name number
[0-9]+\n?\.\.[0-9]              %name range
[0-9]+\n?\.\.\n                 %name open_range    { less(1); return getAcceptedLexeme(); }
\.                              %name dot
[a-z]+                          %name word
[a-z]+/\n=                      %name key
=                               %name equals
`                               %name raw           { for (int c = get(); c != '`' && c != eof;) c = get(); see("raw"); return getAcceptedLexeme(); }
;                               %name remark        { int c; do c = get(); while (c != '\n' && c != eof); if (c != eof) unget(); see("remark"); return getAcceptedLexeme(); }
\n                              %name line_end      { see("line_end"); return getAcceptedLexeme(); }
\(              %push Group     %name group         { see("group"); return getAcceptedLexeme(); }
\(\n=                           %name assign
\ +                             {}
%default                        { see("default"); return getAcceptedLexeme(); }
<<UNKNOWN>>                     { see("unknown"); return Lexeme::unknown_; }
<<EOF>>                         { see("eof"); return Lexeme::eof_; }

%context Group
[0-9]                           { seeBegin("item"); }
[0-9]\n\.\.[0-9]                { seeBegin("range"); }
[\n\.]
\)              %pop
<<UNKNOWN>>                     { seeBegin("failure"); }
%%
    const std::string& getSeen() const { return current.seen; }
    Location getCreated() const { return current.created; }
    Location getCreatedEnd() const { return current.createdEnd; }
