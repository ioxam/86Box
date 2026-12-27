.intel_syntax noprefix
.code32
.text
start:
 cld
 mov edi,0x200000
 mov ecx,0x2000
 mov al,0x5a
 rep stosb
 mov byte ptr [0x201100],0x11
 mov ebp,16
L: mov esi,0x200000
 mov edi,0x201000
 mov ecx,64
 repe cmpsb
 add ebx,ecx
 mov esi,0x200000
 mov edi,0x201000
 mov ecx,1024
 repe cmpsb
 add ebx,ecx
 add ebx,esi
 mov esi,0x200001
 mov edi,0x201001
 mov ecx,300
 repe cmpsw
 add ebx,ecx
 mov esi,0x200000
 mov edi,0x201000
 mov ecx,100
 repe cmpsd
 add ebx,ecx
 mov edi,0x200000
 mov ecx,500
 mov al,0x11
 repne scasb
 add ebx,ecx
 mov edi,0x201000
 mov ecx,0x400
 mov al,0x11
 repne scasb
 add ebx,ecx
 add ebx,edi
 dec ebp
 jnz L
 xor eax,eax
 out 0xf0,al
 hlt
