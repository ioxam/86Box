# Blocks full of x87 loads, stores, register moves and arithmetic: up to the
# 50 instructions of a block; with instructions between them that write many
# temporaries, flags and addresses, or read one segment's base; ahead of
# flags read after them; and ahead of a loop in the same block, which is
# unrolled by the versions and reads the block has so far
.intel_syntax noprefix
.code32
.text
start:
 finit
 mov ebx,0x200000
 xor esi,esi
 mov dword ptr [ebx],0x3f800000
 mov dword ptr [ebx+4],0x3ff80000
 mov dword ptr [ebx+8],0
 mov dword ptr [ebx+12],0x40040000
 fld1
 fldz
 mov ebp,60
# 1: x87 alone, past a block's 50 instructions
L1:
 .rept 8
 fld qword ptr [ebx+8]
 fmul qword ptr [ebx+8]
 fld st(0)
 fadd st(0),st(1)
 fxch st(1)
 fstp qword ptr [ebx+16]
 fstp dword ptr [ebx+24]
 .endr
 .rept 5
 fld1
 fxch st(2)
 fchs
 fstp st(1)
 fabs
 fldz
 fst st(1)
 fstp st(0)
 .endr
 dec ebp
 jnz L1
# 2: with the temporaries' and the address's versions used up around it
 mov ebp,60
 mov ecx,3
L2:
 .rept 6
 fld qword ptr [ebx+8]
 rcl eax,cl
 fstp qword ptr [ebx+esi*4+16]
 shld eax,edx,cl
 xadd dword ptr [ebx+esi*8+32],eax
 pushad
 popad
 fadd qword ptr [ebx+esi*8+8]
 adc eax,[ebx+esi*4+4]
 fild dword ptr [ebx+esi*2+4]
 bswap eax
 fistp dword ptr [ebx+36]
 cmpxchg dword ptr [ebx+esi*8+40],edx
 .endr
 dec ebp
 jnz L2
# 3: the flags of an instruction before the x87 one read after it
 mov ebp,60
L3:
 .rept 6
 cmp eax,ebp
 fld dword ptr [ebx]
 setb dl
 fxch st(1)
 adc eax,ecx
 fstp st(0)
 jo 1f
1:
 sbb edx,eax
 .endr
 dec ebp
 jnz L3
# 4: loops in the block that x87 instructions lead, more of them each time
 .irp n,1,3,6,9,12,16
 mov ebp,20
4:
 .rept \n
 fld qword ptr [ebx+8]
 fstp dword ptr [ebx+24]
 .endr
 mov ecx,40
5:
 add eax,[ebx+4]
 dec ecx
 jnz 5b
 dec ebp
 jnz 4b
 mov ebp,20
4:
 .rept \n
 fld st(0)
 fstp st(1)
 .endr
 mov ecx,40
5:
 lea eax,[eax+ecx*2+1]
 dec ecx
 jnz 5b
 dec ebp
 jnz 4b
 .endr
 xor eax,eax
 out 0xf0,al
 hlt
