.intel_syntax noprefix
.code32
.text
start:
 mov ebx,0x200000
 mov dword ptr [ebx],0
L: mov eax,[ebx]
 test eax,eax
 jz L
 xor eax,eax
 out 0xf0,al
 hlt
