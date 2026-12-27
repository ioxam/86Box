.intel_syntax noprefix
.code32
.text
start:
 xor ebx,ebx
 xor edx,edx
O: mov ecx,6
I: add edx,ecx
 dec ecx
 jnz I
 inc ebx
 cmp ebx,200
 jb O
 xor eax,eax
 out 0xf0,al
 hlt
