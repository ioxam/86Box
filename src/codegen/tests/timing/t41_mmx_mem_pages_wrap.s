# MMX instructions with an m64 whose end passes 4 GB in a flat segment, on an
# absent page: #PF, the handlers' limit check wrapping as the compiled one
# does. ESI gathers the exceptions in the order they come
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
 mov word ptr [ebx+0x100],0x7ff
 mov dword ptr [ebx+0x102],edi
 lidt [ebx+0x100]
 mov eax,cr0
 or eax,0x20
 mov cr0,eax
 mov dword ptr [ebx+8],0x00020001
 mov dword ptr [ebx+12],0x00040003
 xor esi,esi
 mov ecx,16
L2:
 lea eax,[ebx+8]
 cmp ecx,4
 ja 1f
 mov eax,0xfffffffc
1:
 jmp 2f
2:
 paddw mm0,[eax]
 lea eax,[ebx+16]
 cmp ecx,3
 ja 1f
 mov eax,0xfffffff9
1:
 jmp 2f
2:
 movq [eax],mm0
 dec ecx
 jnz L2
 emms
 xor eax,eax
 out 0xf0,al
 hlt
gp:
 lea esi,[esi*4+1]
 lea esi,[esi*4+esi]
 lea eax,[ebx+8]
 add esp,4
 iretd
pf:
 lea esi,[esi*4+2]
 lea esi,[esi*4+esi]
 lea eax,[ebx+8]
 add esp,4
 iretd
