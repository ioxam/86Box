.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov dword ptr [ebx],7
 fld1
 fld1
 mov ecx,50
L: ffree st(3)
 fxch st(3)
 ffree st(3)
 fld st(5)
 fstp st(0)
 fincstp
 fild dword ptr [ebx]
 fincstp
 fld1
 add eax,ecx
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
