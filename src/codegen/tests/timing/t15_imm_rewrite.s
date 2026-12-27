.intel_syntax noprefix
.code32
.text
start:
 mov ebp,64
L: mov ecx,4
 mov ebx,0x100801
W: mov byte ptr [ebx],cl
 add byte ptr [ebx],al
 inc ebx
 dec ecx
 jnz W
 call 0x100800 - 0x100000 + start
 add esi,eax
 dec ebp
 jnz L
 jmp done
.org 0x800
 mov eax,0x12345678
 ret
done:
 xor eax,eax
 out 0xf0,al
 hlt
