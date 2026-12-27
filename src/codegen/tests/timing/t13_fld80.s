.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov dword ptr [ebx+1],0x12345678
 mov dword ptr [ebx+5],0x9abcdef0
 mov word ptr [ebx+9],0x3fff
 mov dword ptr [ebx+0x40],0x12345678
 mov dword ptr [ebx+0x44],0x9abcdef0
 mov word ptr [ebx+0x48],0x4001
 mov ecx,8
L: fld tbyte ptr [ebx+1]
 fld tbyte ptr [ebx+0x40]
 faddp st(1),st
 fstp tbyte ptr [ebx+0x21]
 fld tbyte ptr [ebx+2]
 fstp tbyte ptr [ebx+0x60]
 fld tbyte ptr [ebx+0x40]
 fstp tbyte ptr [ebx+0x80]
 fld tbyte ptr [ebx+0xffa]
 fstp tbyte ptr [ebx+0x1ffb]
 dec ecx
 jnz L
 mov eax,[ebx+0x21]
 xor eax,eax
 out 0xf0,al
 hlt
