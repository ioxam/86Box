.intel_syntax noprefix
.code32
.text
start:
 mov ecx,200
L: call R
 dec ecx
 jnz L
 jmp done
R: add eax,ecx
 xor edx,eax
 ret
done:
 xor eax,eax
 out 0xf0,al
 hlt
