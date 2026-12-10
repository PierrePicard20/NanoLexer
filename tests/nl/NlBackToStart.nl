%name NlBackToStart
%%
(abc)*d
(abc)*<         %push Inner
(abc)*[ ]
%context Inner
(xy)*z
(xy)*>          %pop
