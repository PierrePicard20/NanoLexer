%%
[0-9]+/\.\.         %name bound
[0-9]+\.[0-9]*      %name number
[0-9]+              %name integer
[0-9]+\.\.\.!       %name open_range
\.\.                %name dots
\.                  %name dot
if/\(               %name if_call
[a-z]+              %name word
\(                  %name open
#/[0-9]+            %name hash
@@/(=|\-)*;          %name marker
[=;\-]               %name sign
