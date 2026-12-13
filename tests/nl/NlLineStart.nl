%%
^#[a-z]+            %name directive
[a-z#]+             %name text
^=+/[a-z]           %name heading
^\-/\-+             %name rule_mark
^%$                 %name percent_line
^;|:                %name mark
\+[a-z]+$           %name last
[=%;:\+\-]          %name punct
\ +                 %name blank
\n                  %name new_line
