.intel_syntax noprefix
.code32
.text
start:
 mov ebp,4
L: mov esi,0x300000
 mov ecx,300
P: add eax,[esi]
 mov [esi+8],eax
 add eax,[esi+0xffe]
 mov [esi+0xffd],ebx
 add esi,0x1000
 dec ecx
 jnz P
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
