.intel_syntax noprefix
.code32
.text
start:
 cld
 mov ebp,8
L: mov esi,0x200000
 mov edi,0x210000
 mov ecx,4096
 rep movsb
 mov esi,0x200003
 mov edi,0x210101
 mov ecx,1000
 rep movsd
 mov esi,0x200000
 mov edi,0x200001
 mov ecx,63
 rep movsb
 mov esi,0x200100
 mov edi,0x200101
 mov ecx,100
 rep movsw
 mov esi,0x200000
 mov edi,0x220ff8
 mov ecx,7
 rep movsd
 xor ecx,ecx
 rep movsb
 mov ecx,1
 rep movsd
 std
 mov esi,0x2007ff
 mov edi,0x230fff
 mov ecx,600
 rep movsb
 mov esi,0x2007fc
 mov edi,0x2307fe
 mov ecx,300
 rep movsd
 cld
 mov edi,0x240000
 mov ecx,333
 mov eax,ebp
 rep stosd
 mov edi,0x240003
 mov ecx,777
 rep stosb
 mov edi,0x240ffe
 mov ecx,17
 rep stosw
 add eax,[0x210050]
 add eax,[0x230800]
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
