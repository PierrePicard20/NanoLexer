%state {
    int lines = 0;    // line ends read by Tag
    int words = 0;    // pushes of Word, counted by the pushing rule of Tag
}
%%
\<+         %push Tag
[a-z]+      %name word

%context Tag
\n                      { lines++; }
\r                      { lines += 100; }
@+          %push Word  { words++; }
\>          %pop

%context Word
\n[a-z]     %pop
%%
    int getLines() const { return current.lines; }
    int getWords() const { return current.words; }
