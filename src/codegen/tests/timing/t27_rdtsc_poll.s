.intel_syntax noprefix
.code32
.text
start:
 mov ebp,20
O: rdtsc
 mov ebx,eax
L: rdtsc
 sub eax,ebx
 cmp eax,2000
 jb L
 dec ebp
 jnz O
 xor eax,eax
 out 0xf0,al
 hlt
