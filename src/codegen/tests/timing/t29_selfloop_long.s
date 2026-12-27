.intel_syntax noprefix
.code32
.text
start:
 mov ecx,50000
L: add eax,ecx
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
