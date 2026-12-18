%{
// get() and unget() in a main-context action: a C++ raw string literal R"delim( ... )delim", whose closing sequence
// depends on the opening one.
enum class NlRawStringKind { word, raw, unterminated, end, unknown };

struct NlRawStringToken
{
    NlRawStringKind kind;
    std::string text;
};
%}
%%
%type NlRawStringToken
R\"[a-z]*\(     {
                    // reads up to )delim", or gives back everything read when it is missing
                    const std::size_t openLength = getMatchString().size();
                    const std::string close = ")" + std::string(getMatchString().substr(2, openLength - 3)) + "\"";
                    int read = 0;
                    for (int c = get(); c != Traits::eof(); c = get())
                    {
                        read++;
                        auto text = getMatchString();
                        if (text.size() >= openLength + close.size() && text.ends_with(close))
                            return NlRawStringToken{ NlRawStringKind::raw, std::string(text) };
                    }
                    while (read-- > 0)
                        unget();
                    return NlRawStringToken{ NlRawStringKind::unterminated, std::string(getMatchString()) };
                }
[a-z]+          { return NlRawStringToken{ NlRawStringKind::word, std::string(getMatchString()) }; }
[ \t\n]+
<<EOF>>         { return NlRawStringToken{ NlRawStringKind::end, "" }; }
<<UNKNOWN>>     { return NlRawStringToken{ NlRawStringKind::unknown, std::string(getMatchString()) }; }
