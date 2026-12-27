.intel_syntax noprefix
.code32
.text
start:
 mov ebp,20
L: push sp
 pop dx
 push esp
 pop ecx
 push sp
 pop dx
 push esp
 pop ecx
 push sp
 pop dx
 push esp
 pop ecx
 push eax
 pop edx
 push eax
 pop edx
 push ebx
 push esi
 pop edi
 pop eax
 pushad
 popad
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
