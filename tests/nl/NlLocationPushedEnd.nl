%locations
%%
\(      %push Group     %name group

%context Group
[a-z]   { getEndLocation(); }
\)      %pop
<<UNKNOWN>> { getEndLocation(); }
