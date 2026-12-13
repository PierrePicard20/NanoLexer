%%
[a-z]+$             %name last_word
[a-z]+              %name word
[0-9]+              %name number
[0-9]+$             %name last_number
=x$                 %name first_at_end
=x\n                %name with_newline
:x\n                %name before_anchor
:x$                 %name anchor_after
#(a\n?)$            %name optional_newline
.                   %name other
\n                  %name new_line
