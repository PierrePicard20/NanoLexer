%state {
    int read = 0;    // "b" read by C
}
%%
a/bcd               %push C         %name push_final
x/yzz+              %push C         %name push_fallthrough
abc                 %name abc
xyz                 %name xyz
d                   %name d
z                   %name z

%context C
b                                   { read++; }
!                   %pop
%%
    int getRead() const { return current.read; }
