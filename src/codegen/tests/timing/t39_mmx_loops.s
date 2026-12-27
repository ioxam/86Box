# Short loops of MMX instructions entered with the CPU in MMX mode already,
# of a trip count that is no multiple of an unrolled block's; and PMULLW and
# PMULHW of memory off alignment
.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 mov dword ptr [ebx],0x00010002
 mov dword ptr [ebx+4],0x00030004
 movq mm0,[ebx]
 movq mm1,[ebx]
 mov ebp,30
L1:
 .irp n,3,7,11,13
 pxor mm7,mm5
 mov ecx,\n
1:
 paddsb mm4,mm1
 movq mm3,[ebx+0x2a]
 dec ecx
 jnz 1b
 pxor mm6,mm5
 mov ecx,\n
2:
 paddw mm0,mm1
 movd eax,mm0
 movd mm2,eax
 dec ecx
 jnz 2b
 .endr
 dec ebp
 jnz L1
 mov ebp,60
L2:
 .irp d,0,1,2,4,5,8
 pmullw mm1,[ebx+\d]
 pmulhw mm2,[ebx+\d]
 paddw mm1,[ebx+\d]
 .endr
 dec ebp
 jnz L2
 movd eax,mm1
 emms
 xor eax,eax
 out 0xf0,al
 hlt
