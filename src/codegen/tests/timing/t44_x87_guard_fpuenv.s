# What keeps an x87 instruction from running changes between two of them in one
# block, only in the last iterations, when the block is compiled:
# 1: FLDCW unmasks the zero divide the FDIV before it left flagged: the FADD
#    after it raises #MF;
# 2: MOV CR0 sets TS: the FADD after it raises #NM;
# 3: LMSW does;
# 4: FLDENV brings a zero divide back, not masked, with the control word there
#    is: the FLD after it raises #MF.
# ESI gathers the exceptions in the order they come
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
start:
 mov ebp,0x100000
 mov ebx,0x200000
 mov edi,0x210000
 gate 7,nm
 gate 16,mf
 mov word ptr [ebx+0x100],0x7ff
 mov dword ptr [ebx+0x102],edi
 lidt [ebx+0x100]
 mov eax,cr0
 or eax,0x20
 mov cr0,eax
 finit
 mov dword ptr [ebx+8],0
 mov dword ptr [ebx+12],0x3ff80000    # 1.5
 mov word ptr [ebx+16],0x37f          # everything masked
 mov word ptr [ebx+18],0x37b          # zero divide not masked
 mov dword ptr [ebx+20],0x3f800000    # 1.0
 mov dword ptr [ebx+24],0
 xor esi,esi
 mov ecx,24
L1:
 lea edx,[ebx+20]
 lea edi,[ebx+16]
 cmp ecx,4
 ja 1f
 lea edx,[ebx+24]
 lea edi,[ebx+18]
1:
 jmp 2f                     # one block for all iterations
2:
 fld qword ptr [ebx+8]
 fdiv dword ptr [edx]
 fldcw [edi]
 fadd qword ptr [ebx+8]
 fstp qword ptr [ebx+0x300]
 fnclex
 fldcw [ebx+16]
 dec ecx
 jnz L1
 mov ecx,24
L2:
 mov eax,cr0
 mov edx,eax
 cmp ecx,4
 ja 1f
 or edx,8
1:
 jmp 2f
2:
 fld qword ptr [ebx+8]
 mov cr0,edx
 fadd qword ptr [ebx+8]
 fstp qword ptr [ebx+0x308]
 dec ecx
 jnz L2
 mov ecx,24
L3:
 smsw ax
 cmp ecx,4
 ja 1f
 or eax,8
1:
 jmp 2f
2:
 fld qword ptr [ebx+8]
 lmsw ax
 fadd qword ptr [ebx+8]
 fstp qword ptr [ebx+0x310]
 dec ecx
 jnz L3
 fldcw [ebx+18]
 fnstenv [ebx+0x200]
 fnstenv [ebx+0x220]
 mov word ptr [ebx+0x224],4           # the same, with a zero divide flagged
 mov ecx,24
L4:
 lea edx,[ebx+0x200]
 cmp ecx,4
 ja 1f
 lea edx,[ebx+0x220]
1:
 jmp 2f
2:
 fldz
 fstp st(0)
 fldenv [edx]
 fld qword ptr [ebx+8]
 fstp qword ptr [ebx+0x318]
 dec ecx
 jnz L4
 fnstsw [ebx+4]
 mov [ebx],esi
 xor eax,eax
 out 0xf0,al
 hlt
mf:
 fnclex
 imul esi,esi,7
 add esi,ecx
 iretd
nm:
 clts
 imul esi,esi,11
 add esi,ecx
 iretd
