.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
L: mov ax,ss
 mov ss,ax
 add ebx,1
 mov ss,ax
 inc esi
 sti
 inc edx
 cli
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
