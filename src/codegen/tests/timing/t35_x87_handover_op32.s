.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov ecx,50
L: ffree st(0)
 ffree st(1)
 fnstcw [ebx+0x10]
 .byte 0x66,0xd9,0xc9
 fnstenv [ebx+0x20]
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
