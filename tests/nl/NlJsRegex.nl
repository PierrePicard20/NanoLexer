%{
// get() in a main-context action, and less() to give back: a JavaScript regular expression literal, which only the
// previous lexeme tells from a division.
enum class NlJsRegexKind { identifier, operator_, division, regex, end, unknown };

struct NlJsRegexToken
{
    NlJsRegexKind kind;
    std::string text;
};
%}
%state {
    bool regexAllowed = true;   // a '/' here starts a regular expression: no operand before it
}
%%
%type NlJsRegexToken
[a-z]+          { regexAllowed = false; return NlJsRegexToken{ NlJsRegexKind::identifier, std::string(getMatchString()) }; }
[=;]            { regexAllowed = true; return NlJsRegexToken{ NlJsRegexKind::operator_, std::string(getMatchString()) }; }
\/              {
                    if (regexAllowed)
                    {
                        // reads up to the closing '/', outside of a class [...], stopping at a line end
                        bool inClass = false;
                        for (int c = get(); c != Traits::eof() && c != '\n'; c = get())
                        {
                            if (c == '\\')
                            {
                                c = get();
                                if (c == Traits::eof() || c == '\n')
                                    break;
                            }
                            else if (c == '[')
                                inClass = true;
                            else if (c == ']')
                                inClass = false;
                            else if (c == '/' && !inClass)
                            {
                                regexAllowed = false;
                                return NlJsRegexToken{ NlJsRegexKind::regex, std::string(getMatchString()) };
                            }
                        }
                        less(1);
                    }
                    regexAllowed = true;
                    return NlJsRegexToken{ NlJsRegexKind::division, std::string(getMatchString()) };
                }
[ \t\n]+
<<EOF>>         { return NlJsRegexToken{ NlJsRegexKind::end, "" }; }
<<UNKNOWN>>     { return NlJsRegexToken{ NlJsRegexKind::unknown, std::string(getMatchString()) }; }
