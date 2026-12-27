.intel_syntax noprefix
.code32
.text
start:
 mov ecx,8
L: mov eax,[0x6000]
 invlpg [0x6000]
 add ebx,[0x7000]
 invlpg [0x7000]
 dec ecx
 jnz L
 mov ecx,8
M: mov eax,cr3
 mov cr3,eax
 add ebx,[0x8000]
 dec ecx
 jnz M
 xor eax,eax
 out 0xf0,al
 hlt
