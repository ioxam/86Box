.intel_syntax noprefix
.code32
.text
start:
 mov ebx,200
O: mov ecx,8
I: add eax,ecx
 loop I
 dec ebx
 jnz O
 xor eax,eax
 out 0xf0,al
 hlt
