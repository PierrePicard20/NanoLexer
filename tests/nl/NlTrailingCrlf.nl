%state {
    int words = 0;      // sum of the lengths of the matches up to the end of each "[a-z]+/\n" of Block
    int lines = 0;      // line ends read by Block
}
%%
[a-z]+/\n           %name last_word
[a-z]+              %name word
[0-9]+/\n\n         %name last_number
[0-9]+              %name number
\n/\-+               %name underlined
\n                  %name new_line
\-+                 %name dashes
\{                  %push Block     %name block

%context Block
[a-z]+/\n                           { words += getMatchLength(); }
\n/x+                               { lines += 100; }
\n                                  { lines++; }
x                                   { lines += 10000; }
\}/\n               %pop
%%
    int getWords() const { return current.words; }
    int getLines() const { return current.lines; }
