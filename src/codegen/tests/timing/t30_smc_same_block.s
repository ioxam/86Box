.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
 jmp L
.org 0x40
L: mov byte ptr [0x100047],cl
 mov eax,0x12345678
 add ebx,eax
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
