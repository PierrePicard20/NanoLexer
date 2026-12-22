%name NlUnicodeIdentifier
Start       \p{XID_Start}
Continue    \p{XID_Continue}
%%
{Start}{Continue}*                  %name identifier
\p{Decimal Number}+                 %name number
[\p{White_Space}\p{sc = Zzzz}]+     %name blank
%%
