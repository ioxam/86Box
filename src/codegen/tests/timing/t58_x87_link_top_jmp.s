# A block without x87 code that jumps to one compiled for the TOP of its
# first runs, taken until the jump is linked and then with another TOP, with
# no block compiled and no C run in between: every round uses new copies of
# both blocks, called from the same places.
.code32
.text
start:
 fninit
 movl $0x40200000,0x200020
 mov $0x200020,%ebx
 mov $0x400000,%edx
 mov $0,%ebp
0: movl $0x90000beb,(%edx)     # JMP +0Bh / NOP ...
 movl $0x03d903d9,0x0d(%edx)   # FLD m32 [EBX] twice
 movl $0xd903dec1,0x11(%edx)
 movb $0xde,0x11(%edx)         # FADDP ST(1)
 movb $0xc1,0x12(%edx)
 movl $0xc3241c10,0x13(%edx)
 movw $0x1bd9,0x13(%edx)       # FSTP m32 [EBX]
 movb $0xc3,0x15(%edx)         # RET
 fldz
 xor %edi,%edi
1: mov $30,%ecx
2: call *%edx
 movl $0x40200000,(%ebx)
 dec %ecx
 jnz 2b
 xor $1,%edi
 jz 3f
 fldz                          # the second time with another TOP
 jmp 1b
3: fstp %st(0)
 fstp %st(0)
 mov 0x200020,%eax
 add %eax,0x200024
 add $0x80,%edx
 inc %ebp
 cmp $24,%ebp
 jb 0b
 xor %eax,%eax
 out %al,$0xf0
 hlt
