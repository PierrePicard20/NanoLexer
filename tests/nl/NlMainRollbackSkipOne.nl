%{
// As NlMainRollback.nl, with the recovery "skip one char": the tag <a> beside the longer <!--.
%}
%recovery char
%state {
    int letters = 0;    // letters read by Tag
}
%%
<                   %push Tag       %name tag
"<!--"                              %name comment_start
[a-z]+                              %name word
[^<a-z]                             %name punctuation

%context Tag
[a-z]                               { letters++; }
!
>                   %pop
%%
    int getLetters() const { return current.letters; }
