# A block with more jumps out than it has link slots, each taken in turn, and
# blocks whose jumps out go to where another block's do.
.code32
.text
start:
 mov $0x12345679,%eax
 xor %edx,%edx
 mov $4001,%ecx
L: imul $0x41c64e6d,%eax,%eax
 add $12345,%eax
 bt $16,%eax
 jc X1
 bt $17,%eax
 jc X2
 bt $18,%eax
 jc X3
 bt $19,%eax
 jc X4
 bt $20,%eax
 jc X5
 inc %edx
 jmp N
X1: add $3,%edx
 bt $21,%eax
 jc X3
 jmp N
X2: rol $5,%edx
 bt $22,%eax
 jnc X4
 jmp N
X3: xor $0x55,%edx
 jmp N
X4: sub $9,%edx
 jmp X5
X5: bswap %edx
N: dec %ecx
 jnz L
 mov %edx,0x200000
 mov %eax,0x200004
 xor %eax,%eax
 out %al,$0xf0
 hlt
