# The TSC written, forwards and back, between loops of linked blocks that
# read it.
.code32
.text
start:
 xor %edi,%edi
 mov $20,%ebp
0: mov $0x10,%ecx
 rdmsr
 test $1,%ebp
 jz 1f
 add $1000003,%eax
 adc $0,%edx
 jmp 2f
1: sub $1000001,%eax
 sbb $0,%edx
2: wrmsr
 mov $30,%esi
3: rdtsc
 xor %eax,%edi
 rol $1,%edi
 jmp 4f
4: imul %esi,%edi
 jmp 5f
5: dec %esi
 jnz 3b
 dec %ebp
 jnz 0b
 mov %edi,0x200000
 xor %eax,%eax
 out %al,$0xf0
 hlt
