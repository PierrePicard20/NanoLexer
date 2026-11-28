%name NlUserCode
%{
#include <vector>

// declared before the lexer class, outside its namespace
struct NlUserCodeWord
{
    std::string text;
    int line;
};
%}
%state {
    std::vector<NlUserCodeWord> words;  // copied at each accept: acceptable only for small test inputs
    int line = 1;
}
%%
[a-z]+          { words.push_back({ std::string(getMatchString()), line }); return getAcceptedLexeme(); }
\n              { line++; }
[ \t]+          {}
%%
    int getLine() const { return current.line; }
    const std::vector<NlUserCodeWord>& getWords() const { return current.words; }
