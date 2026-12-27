.intel_syntax noprefix
.code32
.text
start:
 cld
 mov ebp,20
L: mov esi,0x200000
 mov edi,0x204000
 lodsb
 stosb
 lodsd
 stosd
 movsd
 movsw
 movsb
 scasw
 cmpsb
 mov ecx,50
 mov al,0x77
 rep scasb
 mov ecx,20
 rep lodsb
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
