.intel_syntax noprefix
.code32
.text
start:
 mov ecx,64
L: test ecx,1
 jz a
 inc eax
a: test ecx,2
 jnz b
 inc edx
b: jmp c
 nop
c: call R
 dec ecx
 jnz L
 jmp done
R: add esi,ecx
 ret
done:
 xor eax,eax
 out 0xf0,al
 hlt
