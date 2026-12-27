.intel_syntax noprefix
.code32
.text
start:
 mov ecx,1024
 xor ebx,ebx
 mov eax,1
L: call 0x100800 - 0x100000 + start
 test ecx,15
 jnz n
 inc ebx
 and ebx,7
 mov dl,byte ptr [0x100700+ebx]
 mov byte ptr [0x100800],dl
n: dec ecx
 jnz L
 jmp done
.org 0x700
 .byte 0x05,0x15,0x0d,0x1d,0x25,0x2d,0x35,0x3d
.org 0x800
 add eax,0x11111111
 ret
done:
 xor eax,eax
 out 0xf0,al
 hlt
