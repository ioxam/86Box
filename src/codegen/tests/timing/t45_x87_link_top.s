# A block of x87 code compiled for one TOP and linked to; then entered from
# another place with another TOP, which compiles it again without one; then
# from the first place as before.
.code32
.text
start:
 fninit
 movl $0,0x200020
 fldz
 mov $0x400000,%edx
 mov $20,%edi
0: movl $0x909008d8,(%edx)   # FMUL m32 / RET, new code each round
 movl $0x05d9,(%edx)         # FLD m32 [200020h]
 movl $0x00200020,2(%edx)
 movl $0xc3c1de,6(%edx)      # FADDP ST(1) / RET
 mov $12,%ecx
1: call *%edx
 dec %ecx
 jnz 1b
 test $1,%edi
 jz 2f
 fldz
 call *%edx
 fstp %st(0)
2: mov $12,%ecx
 jmp 3f
3: add $0x40,%edx
 cmp $0x400500,%edx
 jb 4f
4: sub $0x40,%edx
 test $2,%edi
 jz 5f
 fldz
 call *%edx
 fstp %st(0)
5: mov $12,%ecx
6: call *%edx
 dec %ecx
 jnz 6b
 add $0x40,%edx
 dec %edi
 jnz 0b
 fstps 0x200024
 xor %eax,%eax
 out %al,$0xf0
 hlt
