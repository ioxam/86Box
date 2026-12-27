# Memory accesses.
# 49152 copies of a routine of about 240 bytes, one each 256 bytes from
# 300000h, called in turn 4 times: together they compile to more than the
# recompiler's code memory holds, which deletes every block, also one that
# others are linked to and with a compile under way.
.code32
.text
start:
 mov $0x280000,%ebx
 mov $0x100000 + R - start,%esi
 mov $0x300000,%edi
 mov $64,%ecx
 rep movsl
 mov $0x300000,%esi         # copy it on up to F00000h
 mov $(0xc00000 - 256) / 4,%ecx
 rep movsl
 mov %ebx,%edi              # the data: 1, 2, 3...
 mov $32,%ecx
1: mov %ecx,(%edi)
 add $4,%edi
 dec %ecx
 jnz 1b
 xor %eax,%eax
 mov $4,%edi
2: mov $0x300000,%esi
3: call *%esi
 add $256,%esi
 cmp $0xf00000,%esi
 jb 3b
 dec %edi
 jnz 2b
 mov 0(%ebx),%eax
 mov %eax,2097152
 mov 4(%ebx),%eax
 mov %eax,2097156
 mov 8(%ebx),%eax
 mov %eax,2097160
 mov 12(%ebx),%eax
 mov %eax,2097164
 mov 16(%ebx),%eax
 mov %eax,2097168
 mov 20(%ebx),%eax
 mov %eax,2097172
 mov 24(%ebx),%eax
 mov %eax,2097176
 mov 28(%ebx),%eax
 mov %eax,2097180
 mov 32(%ebx),%eax
 mov %eax,2097184
 mov 36(%ebx),%eax
 mov %eax,2097188
 mov 40(%ebx),%eax
 mov %eax,2097192
 mov 44(%ebx),%eax
 mov %eax,2097196
 mov 48(%ebx),%eax
 mov %eax,2097200
 mov 52(%ebx),%eax
 mov %eax,2097204
 mov 56(%ebx),%eax
 mov %eax,2097208
 mov 60(%ebx),%eax
 mov %eax,2097212
 mov 64(%ebx),%eax
 mov %eax,2097216
 mov 68(%ebx),%eax
 mov %eax,2097220
 mov 72(%ebx),%eax
 mov %eax,2097224
 mov 76(%ebx),%eax
 mov %eax,2097228
 mov 80(%ebx),%eax
 mov %eax,2097232
 mov 84(%ebx),%eax
 mov %eax,2097236
 mov 88(%ebx),%eax
 mov %eax,2097240
 mov 92(%ebx),%eax
 mov %eax,2097244
 mov 96(%ebx),%eax
 mov %eax,2097248
 mov 100(%ebx),%eax
 mov %eax,2097252
 mov 104(%ebx),%eax
 mov %eax,2097256
 mov 108(%ebx),%eax
 mov %eax,2097260
 mov 112(%ebx),%eax
 mov %eax,2097264
 mov 116(%ebx),%eax
 mov %eax,2097268
 mov 120(%ebx),%eax
 mov %eax,2097272
 mov 124(%ebx),%eax
 mov %eax,2097276
 xor %eax,%eax
 out %al,$0xf0
 hlt
R:
 mov 0(%ebx),%eax
 xor %eax,64(%ebx)
 movzwl 1(%ebx),%edx
 add %dl,64(%ebx)
 mov 4(%ebx),%eax
 xor %eax,84(%ebx)
 movzwl 3(%ebx),%edx
 add %dl,67(%ebx)
 mov 8(%ebx),%eax
 xor %eax,104(%ebx)
 movzwl 5(%ebx),%edx
 add %dl,70(%ebx)
 mov 12(%ebx),%eax
 xor %eax,124(%ebx)
 movzwl 7(%ebx),%edx
 add %dl,73(%ebx)
 mov 16(%ebx),%eax
 xor %eax,80(%ebx)
 movzwl 9(%ebx),%edx
 add %dl,76(%ebx)
 mov 20(%ebx),%eax
 xor %eax,100(%ebx)
 movzwl 11(%ebx),%edx
 add %dl,79(%ebx)
 mov 24(%ebx),%eax
 xor %eax,120(%ebx)
 movzwl 13(%ebx),%edx
 add %dl,82(%ebx)
 mov 28(%ebx),%eax
 xor %eax,76(%ebx)
 movzwl 15(%ebx),%edx
 add %dl,85(%ebx)
 mov 32(%ebx),%eax
 xor %eax,96(%ebx)
 movzwl 17(%ebx),%edx
 add %dl,88(%ebx)
 mov 36(%ebx),%eax
 xor %eax,116(%ebx)
 movzwl 19(%ebx),%edx
 add %dl,91(%ebx)
 mov 40(%ebx),%eax
 xor %eax,72(%ebx)
 movzwl 21(%ebx),%edx
 add %dl,94(%ebx)
 mov 44(%ebx),%eax
 xor %eax,92(%ebx)
 movzwl 23(%ebx),%edx
 add %dl,97(%ebx)
 mov 48(%ebx),%eax
 xor %eax,112(%ebx)
 movzwl 25(%ebx),%edx
 add %dl,100(%ebx)
 mov 52(%ebx),%eax
 xor %eax,68(%ebx)
 movzwl 27(%ebx),%edx
 add %dl,103(%ebx)
 mov 56(%ebx),%eax
 xor %eax,88(%ebx)
 movzwl 29(%ebx),%edx
 add %dl,106(%ebx)
 mov 60(%ebx),%eax
 xor %eax,108(%ebx)
 movzwl 31(%ebx),%edx
 add %dl,109(%ebx)
 ret
 .org R - start + 256
