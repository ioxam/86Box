# Blocks full of MMX instructions, up to the 50 instructions of a block; a
# loop of MMX instructions short enough to unroll; MMX ahead of a loop in the
# same block; and MMX with x87 instructions
.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 xor esi,esi
 mov dword ptr [ebx],0x00010002
 mov dword ptr [ebx+4],0x00030004
 movq mm0,[ebx]
 movq mm1,[ebx]
 movq mm2,[ebx]
 mov ebp,60
# 1: MMX alone
L1:
 .rept 9
 movq mm3,[ebx+esi*8]
 paddw mm0,mm1
 pmullw mm1,mm0
 psllq mm0,3
 movq [ebx+8],mm0
 punpcklbw mm2,mm3
 pxor mm0,mm2
 packuswb mm1,mm0
 .endr
 dec ebp
 jnz L1
# 2: with the temporaries' and the address's versions used up around it
 mov ebp,60
 mov ecx,3
L2:
 .rept 7
 movq mm3,[ebx+esi*8]
 rcl eax,cl
 paddb mm3,mm0
 shld eax,edx,cl
 movd [ebx+esi*4+16],mm3
 pushad
 popad
 por mm0,mm3
 adc eax,[ebx+esi*4+4]
 .endr
 dec ebp
 jnz L2
# 3: a loop of MMX instructions
 mov ebp,20
L3:
 mov ecx,60
1:
 paddw mm0,mm1
 pxor mm1,mm0
 dec ecx
 jnz 1b
 dec ebp
 jnz L3
# 4: loops in the block that MMX instructions lead
 .irp n,2,6,12,24
 mov ebp,20
4:
 .rept \n
 paddw mm0,[ebx]
 .endr
 mov ecx,40
5:
 add eax,[ebx+4]
 dec ecx
 jnz 5b
 dec ebp
 jnz 4b
 .endr
# 5: with x87 instructions
 mov ebp,20
L5:
 .rept 4
 movq [ebx+16],mm0
 paddd mm1,mm0
 emms
 fild dword ptr [ebx]
 fadd dword ptr [ebx]
 fld st(0)
 fstp qword ptr [ebx+24]
 fistp dword ptr [ebx+32]
 movq mm0,[ebx+16]
 .endr
 dec ebp
 jnz L5
 emms
 xor eax,eax
 out 0xf0,al
 hlt
