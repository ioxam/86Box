.intel_syntax noprefix
.code32
.text
start:
 mov ebx,0x200000
 mov dword ptr [ebx],0x00010002
 mov dword ptr [ebx+4],0x00030004
 movq mm0,[ebx]
 movq mm1,[ebx]
 mov ecx,100
L: paddw mm0,mm1
 pmullw mm1,mm0
 pmaddwd mm1,mm0
 psllq mm0,3
 movq [ebx+8],mm0
 movq mm2,[ebx+8]
 pxor mm0,mm2
 por mm1,mm2
 punpcklbw mm2,mm1
 dec ecx
 jnz L
 movd eax,mm1
 emms
 xor eax,eax
 out 0xf0,al
 hlt
