%name NlTyped
%{
enum class NlTypedKind { word, number, end, unknown };

struct NlTypedToken
{
    NlTypedKind kind;
    std::string text;
};
%}
%state {
    int blanks = 0;
}
%%
%type NlTypedToken
[a-z]+          { return NlTypedToken{ NlTypedKind::word, std::string(getMatchString()) }; }
[0-9]+          { return NlTypedToken{ NlTypedKind::number, std::string(getMatchString()) }; }
[ \t\n]+
%default        { blanks++; }
<<EOF>>         { return NlTypedToken{ NlTypedKind::end, "" }; }
<<UNKNOWN>>     { return NlTypedToken{ NlTypedKind::unknown, std::string(getMatchString()) }; }
%%
    int getBlanks() const { return current.blanks; }
