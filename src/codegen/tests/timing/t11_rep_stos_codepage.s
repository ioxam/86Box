.intel_syntax noprefix
.code32
.text
start:
 cld
 mov ebp,16
L: mov edi,0x100800
 mov ecx,64
 mov eax,ebp
 rep stosd
 mov edi,0x100900
 mov ecx,200
 rep stosb
 mov esi,0x100800
 mov edi,0x100a00
 mov ecx,40
 rep movsd
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
