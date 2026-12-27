.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
 mov ebx,7
L: mov eax,ecx
 mul ebx
 imul eax,ecx,13
 imul edx
 xor edx,edx
 mov eax,1000000
 div ebx
 shl eax,3
 rol edx,cl
 rcl eax,1
 shrd eax,edx,5
 bt eax,3
 bts edx,7
 bsf esi,eax
 bswap eax
 sar eax,cl
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
