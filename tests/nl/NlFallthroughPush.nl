%state {
    int pushes = 0;    // successful pushes of Name, counted by the pushing rule of the Tag context
}
%%
\<          %push Tag
[a-z]+

%context Tag
@+          %push Name      { pushes++; }
\>          %pop

%context Name
[a-z]+
;           %pop
%%
    int getPushes() const { return current.pushes; }
