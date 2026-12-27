.intel_syntax noprefix
.code32
.text
start:
 mov ecx,100
L: stc
 inc eax
 adc edx,eax
 clc
 dec ebx
 adc esi,ebx
 dec ecx
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
