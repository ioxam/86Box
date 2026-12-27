.intel_syntax noprefix
.code32
.text
start:
 jmp L0
.org 0xff0
L0: mov ecx,100
L: add eax,ecx
 add ebx,eax
 xor edx,ebx
 add esi,edx
 add edi,esi
 add ebp,edi
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
