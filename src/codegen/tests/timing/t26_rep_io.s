.intel_syntax noprefix
.code32
.text
start:
 cld
 mov ebp,16
L: mov esi,0x200000
 mov dx,0x80
 mov ecx,64
 rep outsb
 mov edi,0x205000
 mov ecx,64
 rep insb
 mov ecx,16
 rep outsw
 mov ecx,8
 rep insd
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
