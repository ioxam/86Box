# Compiled x87 instructions with a memory operand that fault:
# 1: a displacement that goes on on a page the block itself has made absent,
#    not yet in the TLB, with an exception pending: #MF first, then #PF at
#    the displacement;
# 2: an m64 whose end passes 4 GB in a flat segment: #GP, no access.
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
 gate 13,gp
 gate 14,pf
 gate 16,mf
 mov word ptr [ebx+0x100],0x7ff
 mov dword ptr [ebx+0x102],edi
 lidt [ebx+0x100]
 mov eax,cr0
 or eax,0x20
 mov cr0,eax
 finit
 mov word ptr [ebx],0x37b
 fldcw [ebx]
 mov dword ptr [ebx+8],0
 mov dword ptr [ebx+12],0x3ff80000
 mov dword ptr [ebx+16],0x3f800000
 mov dword ptr [ebx+20],0
# 1: the stub, its FADD's displacement on both pages
 .att_syntax prefix
 leal stub-start(%ebp),%esi
 movl $0x241000-(cut-stub),%edi
 movl $stub_end-stub,%ecx
 .intel_syntax noprefix
 cld
 rep movsb
 xor esi,esi
 mov ecx,16
L1:
 fld1
 mov edx,0x241003
 lea edi,[ebx+16]
 cmp ecx,4
 ja 1f
 mov edx,0x241002
 test ecx,1
 jz 1f
 lea edi,[ebx+20]
1:
 mov eax,cr3
 mov cr3,eax
 .att_syntax prefix
 movl $0x241000-(cut-stub),%eax
 .intel_syntax noprefix
 call eax
 fnclex
 fstp st(0)
 dec ecx
 jnz L1
# 2
 mov ecx,16
L2:
 lea eax,[ebx+8]
 cmp ecx,4
 ja 1f
 mov eax,0xfffffffc
1:
 fld1
 jmp 2f
2:
 fadd qword ptr [eax]
 fstp st(0)
 fld1
 lea eax,[ebx+24]
 cmp ecx,3
 ja 1f
 mov eax,0xfffffffa
1:
 jmp 2f
2:
 fst qword ptr [eax]
 fstp st(0)
 dec ecx
 jnz L2
 xor eax,eax
 out 0xf0,al
 hlt
stub:
 mov [0x21904],edx
 fdiv dword ptr [edi]
 .byte 0xdc,0x05,0x08,0x00
cut:
 .byte 0x20,0x00
 ret
stub_end:
gp:
 lea esi,[esi*4+1]
 lea esi,[esi*4+esi]
 lea eax,[ebx+8]
 add esp,4
 iretd
pf:
 lea esi,[esi*4+2]
 lea esi,[esi*4+esi]
 mov dword ptr [0x21904],0x241003
 mov eax,cr3
 mov cr3,eax
 add esp,4
 iretd
mf:
 lea esi,[esi*4+3]
 lea esi,[esi*4+esi]
 fnclex
 iretd
