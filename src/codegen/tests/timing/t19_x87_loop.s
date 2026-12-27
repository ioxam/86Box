.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov dword ptr [ebx],0x3f800000
 mov dword ptr [ebx+4],0x40000000
 fld1
 mov ecx,100
L: fld dword ptr [ebx]
 fmul dword ptr [ebx+4]
 fadd st,st(1)
 fsqrt
 fstp dword ptr [ebx+8]
 fild dword ptr [ebx+8]
 fistp dword ptr [ebx+12]
 fxch st(0)
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
