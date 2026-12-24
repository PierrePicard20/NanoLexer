%%
[[a-z]--[aeiou]]+               %name consonants
[aeiou]+                        %name vowels
[\p{L}--\p{ASCII}]+             %name letters
[\p{Nd}&&\p{ASCII}]+            %name digits
[^\p{Any}--[ \n]]               %name blank
