# What a block takes the x87 tags to be is wrong in the last iterations, when
# it is compiled: ECX of 4 and less gets a full stack, an empty one, or other
# tags from an instruction in between. After each block the tag and the status
# word are kept, then the registers. First with every exception masked, then
# with the invalid operation unmasked and its #MF counted
.intel_syntax noprefix
.code32
.text
.macro gate vec, off
 .att_syntax prefix
 leal \off-start(%ebp),%eax
 .intel_syntax noprefix
 mov [edi+\vec*8],ax
 mov word ptr [edi+\vec*8+2],cs
 mov word ptr [edi+\vec*8+4],0x8e00
 shr eax,16
 mov [edi+\vec*8+6],ax
.endm
# the block starts here whichever way it is entered
.macro begin
 jmp 8f
8:
.endm
.macro keep
 call save
.endm
.macro fill many, few
 mov edx,\many
 cmp ecx,4
 ja 1f
 mov edx,\few
1:
 fninit                               # what is left in an empty register is
 .rept 8                              # a number: a NaN takes the slow way,
 fld1                                 # which tests the tag again
 .endr
 fninit
 test edx,edx
 jz 3f
2:
 fld1
 dec edx
 jnz 2b
3:
 mov edx,[ebx+0x34]
 fldcw [ebx+edx+20]
.endm
start:
 mov ebp,0x100000
 mov ebx,0x200000
 mov edi,0x210000
 gate 16,mf
 mov word ptr [ebx+0x100],0x7ff
 mov dword ptr [ebx+0x102],edi
 lidt [ebx+0x100]
 mov eax,cr0
 or eax,0x20
 mov cr0,eax
 xor esi,esi
 mov dword ptr [ebx+8],0
 mov dword ptr [ebx+12],0x3ff80000    # 1.5
 mov dword ptr [ebx+16],0x3fa00000    # 1.25
 mov word ptr [ebx+20],0x37f
 mov word ptr [ebx+22],0x37e          # invalid operation unmasked
 mov dword ptr [ebx+0x30],0x220000    # where the next state goes
 mov dword ptr [ebx+0x34],0           # 0 masked, 2 unmasked
again:
# 1: loads on a full stack
 mov ecx,24
L1:
 fninit
 mov edx,1
 cmp ecx,4
 ja 1f
 mov edx,8
1:
 fld1
 dec edx
 jnz 1b
 mov edx,[ebx+0x34]
 fldcw [ebx+edx+20]
 begin
 fld qword ptr [ebx+8]
 fmul dword ptr [ebx+16]
 fld qword ptr [ebx+8]
 fadd st(0),st(1)
 faddp st(1),st(0)
 fstp qword ptr [ebx+0x40]
 keep
 dec ecx
 jnz L1
# 2: pops and arithmetic on an empty stack
 mov ecx,24
L2:
 fninit
 cmp ecx,4
 jbe 1f
 fld1
 fld1
 fld1
1:
 mov edx,[ebx+0x34]
 fldcw [ebx+edx+20]
 begin
 fadd dword ptr [ebx+16]
 fxch st(1)
 fmulp st(1),st(0)
 fst qword ptr [ebx+0x48]
 fsub qword ptr [ebx+8]
 fstp dword ptr [ebx+0x50]
 fld qword ptr [ebx+8]
 fchs
 keep
 dec ecx
 jnz L2
# 3: FFREE, FINCSTP and FDECSTP in between
 mov ecx,24
L3:
 fninit
 mov edx,[ebx+0x34]
 fldcw [ebx+edx+20]
 begin
 fld qword ptr [ebx+8]
 fld dword ptr [ebx+16]
 ffree st(0)
 fadd qword ptr [ebx+8]
 fincstp
 fmul qword ptr [ebx+8]
 fdecstp
 fld qword ptr [ebx+8]
 fdecstp
 fsub dword ptr [ebx+16]
 fstp dword ptr [ebx+0x54]
 keep
 dec ecx
 jnz L3
# 4: FLDENV brings other tags, EMMS empties them
 fninit
 fld1
 fnstenv [ebx+0x200]
 fnstenv [ebx+0x220]
 mov word ptr [ebx+0x228],0xffff
 mov ecx,24
L4:
 lea edi,[ebx+0x200]
 cmp ecx,4
 ja 1f
 lea edi,[ebx+0x220]
1:
 fninit
 fld1
 mov edx,[ebx+0x34]
 mov ax,[ebx+edx+20]
 mov [ebx+0x200],ax
 mov [ebx+0x220],ax
 begin
 fadd qword ptr [ebx+8]
 fldenv [edi]
 fadd qword ptr [ebx+8]
 fst dword ptr [ebx+0x58]
 fld qword ptr [ebx+8]
 fmulp st(1),st(0)
 keep
 dec ecx
 jnz L4
 pushfd                      # CPUID there?
 pop eax
 mov edx,eax
 xor eax,0x200000
 push eax
 popfd
 pushfd
 pop eax
 cmp eax,edx
 je 5f
 mov eax,1
 push ebx
 cpuid
 pop ebx
 test edx,0x800000
 jz 5f
 mov ecx,24
L5:
 fill 0, 0
 begin
 fld qword ptr [ebx+8]
 fadd qword ptr [ebx+8]
 movq mm1,[ebx+8]
 fadd qword ptr [ebx+8]
 emms
 fadd qword ptr [ebx+8]
 fld dword ptr [ebx+16]
 fstp qword ptr [ebx+0x60]
 keep
 dec ecx
 jnz L5
5:
# 6: what a pop leaves on top is another register
 mov ecx,24
L6:
 fill 2, 0
 begin
 fld qword ptr [ebx+8]
 fstp qword ptr [ebx+0x68]
 fadd qword ptr [ebx+8]
 keep
 dec ecx
 jnz L6
 mov ecx,24
L7:
 fill 3, 0
 begin
 fld qword ptr [ebx+8]
 fld qword ptr [ebx+8]
 fstp qword ptr [ebx+0x68]
 fadd st(0),st(1)
 keep
 dec ecx
 jnz L7
# 7: a push moves the others: ST(1) gets a value and ST(0) stays empty
 mov ecx,24
L8:
 fill 2, 0
 begin
 fadd st(1),st(0)
 fld qword ptr [ebx+8]
 fadd st(0),st(1)
 keep
 dec ecx
 jnz L8
# 8: the register a pop empties holds one push, not two
 mov ecx,24
L9:
 fill 2, 8
 begin
 fstp qword ptr [ebx+0x68]
 fld qword ptr [ebx+8]
 fld qword ptr [ebx+8]
 fmul qword ptr [ebx+8]
 keep
 dec ecx
 jnz L9
# 9: and none after an MMX instruction, which makes all of them valid
 pushfd
 pop eax
 mov edx,eax
 xor eax,0x200000
 push eax
 popfd
 pushfd
 pop eax
 cmp eax,edx
 je 6f
 mov eax,1
 push ebx
 cpuid
 pop ebx
 test edx,0x800000
 jz 6f
 mov ecx,24
L10:
 fill 2, 2
 begin
 fstp qword ptr [ebx+0x68]
 movq mm1,[ebx+8]
 fld qword ptr [ebx+8]
 fadd qword ptr [ebx+8]
 keep
 dec ecx
 jnz L10
6:
 add dword ptr [ebx+0x34],2
 cmp dword ptr [ebx+0x34],2
 je again
 mov [ebx],esi
 xor eax,eax
 out 0xf0,al
 hlt
# the status word, the tags and the registers, into a hash and, for the last
# iterations, memory
save:
 fnstenv [ebx+0x240]
 fnclex
 mov eax,[ebx+0x244]
 and eax,0xffff
 imul esi,esi,31
 add esi,eax
 mov eax,[ebx+0x248]
 and eax,0xffff
 imul esi,esi,31
 add esi,eax
 cmp ecx,4
 ja 7f
 mov edi,[ebx+0x30]
 fnsave [ebx+0x280]
 push ecx
 push esi
 lea esi,[ebx+0x280+28]
 mov ecx,20
 cld
 rep movsd
 pop esi
 pop ecx
 mov [ebx+0x30],edi
7:
 ret
mf:
 fnstsw ax
 and eax,0xffff
 fnclex
 imul esi,esi,7
 add esi,eax
 push edx
 mov dx,0x37f
 mov [ebx+0x70],dx
 fldcw [ebx+0x70]
 pop edx
 iretd
