.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
L: pushfd
 popfd
 sahf
 lahf
 cli
 sti
 cli
 setc dl
 xchg eax,edx
 cmpxchg ebx,ecx
 xadd esi,edx
 cld
 cmc
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
