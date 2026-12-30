%{
// Main context where a longer match may fail after a match of a pushing rule: in "<!a>", "<!" looks like the beginning
// of "<!--", but only "<" is a match, and it pushes the context Tag.
//   <a> or <a;     tag, beside the longer
//     <!--           comment_start
//     <<<            here_string
//     <;b            smiley
//     <12:3          timestamp
//     <→5            link
//     <\n5           numbered_line
//     <=> or <~~>    arrow, and the shorter <= (less_equal)
//     <*) or <:-*)   smiley_kiss, and the shorter <: (digraph)
//   <%a%>          code, a longer pushing rule, beside the longer <%-- (code_comment)
//   1.a;           item of a list, beside the number 1 and the range 1..5
//   f(a)           call, a rule r/s where s has a fixed length, beside the longer f(*) (function_type)
//   @bob:          mention, a rule r/s where only r has a fixed length, beside the longer @bob:c (qualified_name)
//   -a;            bullet, at the beginning of a line, beside the longer --- (separator)
%}
%state {
    int letters = 0;    // letters read by the pushed contexts
}
%%
<                   %push Tag       %name tag
"<!--"                              %name comment_start
"<<<"                               %name here_string
"<;b"                               %name smiley
<[0-9][0-9]:[0-9]                   %name timestamp
<→[0-9]                             %name link
<\n[0-9]                            %name numbered_line
<=                                  %name less_equal
<[=~][=~]*>                         %name arrow
"<:"                                %name digraph
"<*)"|"<:-*)"                       %name smiley_kiss
"<%"                %push Code      %name code
"<%--"                              %name code_comment
[0-9]                               %name number
[0-9]\.             %push Item      %name item
[0-9]\.\.[0-9]                      %name range
[a-z]+                              %name word
[a-z]+/\(           %push Arguments %name call
[a-z]+\(\*\)                        %name function_type
@/[a-z]+            %push Mention   %name mention
@[a-z]+:[a-z]                       %name qualified_name
^\-                 %push Item      %name bullet
^\-\-\-                             %name separator
\n                                  %name line_end
[^<0-9a-z@\n]                       %name punctuation

%context Tag
[a-z]                               { letters++; }
[!<=~%:\*→\n\-]
[>;]                %pop

%context Code
[a-z]                               { letters++; }
\-
"%>"                %pop

%context Item
[a-z]                               { letters++; }
[\.\-]
;                   %pop

%context Arguments
[a-z]                               { letters++; }
[\(\*]
\)                  %pop

%context Mention
[a-z]                               { letters++; }
:                   %pop
%%
    int getLetters() const { return current.letters; }
