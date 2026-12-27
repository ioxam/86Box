.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
L: mov ax,0x10
 mov ds,ax
 mov es,ax
 push ds
 pop fs
 mov ax,0x30
 mov gs,ax
 mov edx,gs:[4]
 mov ax,0x10
 mov gs,ax
 mov ax,ss
 mov ss,ax
 add esp,0
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
