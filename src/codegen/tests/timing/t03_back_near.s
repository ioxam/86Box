.intel_syntax noprefix
.code32
.text
start:
 xor ebx,ebx
O: mov ecx,6
 jmp I
 .fill 400,1,0x90
I: add edx,ecx
 dec ecx
 jnz I
 inc ebx
 cmp ebx,200
 jb O
 xor eax,eax
 out 0xf0,al
 hlt
