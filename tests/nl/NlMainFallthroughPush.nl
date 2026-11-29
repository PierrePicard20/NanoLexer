%state {
    int pops = 0;     // pops of Tag, counted by its %pop rule
    int words = 0;    // words read by Tag
}
%%
\<+         %push Tag
\[          %push Tag
\[\[x
[a-z]+
\{\{+       %push Tag
\{

%context Tag
[a-z]+                  { words++; }
\>          %pop        { pops++; }
%%
    int getPops() const { return current.pops; }
    int getWords() const { return current.words; }
