.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov dword ptr [ebx+13],0x3f800000
 mov word ptr [ebx+19],3
 mov dword ptr [ebx+23],5
 fldz
 mov ecx,50
L: fadd dword ptr [ebx+13]
 fiadd word ptr [ebx+19]
 fisub dword ptr [ebx+23]
 fld dword ptr [ebx+13]
 fst dword ptr [ebx+29]
 fistp dword ptr [ebx+33]
 fild word ptr [ebx+19]
 fistp word ptr [ebx+39]
 fild dword ptr [ebx+23]
 fstp qword ptr [ebx+43]
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
