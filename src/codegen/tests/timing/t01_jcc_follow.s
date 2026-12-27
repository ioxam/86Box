.intel_syntax noprefix
.code32
.text
start:
 xor eax,eax
 xor edx,edx
 mov ecx,200
L: inc eax
 cmp eax,0
 jne f
 nop
f: add edx,1
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
