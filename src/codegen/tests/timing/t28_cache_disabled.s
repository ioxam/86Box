.intel_syntax noprefix
.code32
.text
start:
 mov eax,cr0
 or eax,0x40000000
 mov cr0,eax
 mov ecx,100
 mov ebx,3
L: rcl eax,cl
 add edx,eax
 dec ebx
 jnz s
 mov ebx,3
s: dec ecx
 jnz L
 mov eax,cr0
 and eax,0xbfffffff
 mov cr0,eax
 xor eax,eax
 out 0xf0,al
 hlt
