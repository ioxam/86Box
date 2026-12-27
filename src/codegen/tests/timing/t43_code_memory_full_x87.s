# x87 loads, arithmetic and stores.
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
 fninit
 movl $0x3f800000,2621440
 movl $0x3faa5555,2621444
 movl $0x3fd4aaaa,2621448
 movl $0x3ffeffff,2621452
 movl $0x40295554,2621456
 movl $0x4053aaa9,2621460
 movl $0x407dfffe,2621464
 movl $0x40a85553,2621468
 movl $0x40d2aaa8,2621472
 movl $0x40fcfffd,2621476
 movl $0x41275552,2621480
 movl $0x4151aaa7,2621484
 movl $0x417bfffc,2621488
 movl $0x41a65551,2621492
 movl $0x41d0aaa6,2621496
 movl $0x41fafffb,2621500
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
 flds 0(%ebx)
 fadds 12(%ebx)
 fmuls 32(%ebx)
 fstps 64(%ebx)
 flds 4(%ebx)
 fadds 16(%ebx)
 fmuls 36(%ebx)
 fstps 68(%ebx)
 flds 8(%ebx)
 fadds 20(%ebx)
 fmuls 40(%ebx)
 fstps 72(%ebx)
 flds 12(%ebx)
 fadds 24(%ebx)
 fmuls 44(%ebx)
 fstps 76(%ebx)
 flds 16(%ebx)
 fadds 28(%ebx)
 fmuls 32(%ebx)
 fstps 80(%ebx)
 flds 20(%ebx)
 fadds 0(%ebx)
 fmuls 36(%ebx)
 fstps 84(%ebx)
 flds 24(%ebx)
 fadds 4(%ebx)
 fmuls 40(%ebx)
 fstps 88(%ebx)
 flds 28(%ebx)
 fadds 8(%ebx)
 fmuls 44(%ebx)
 fstps 92(%ebx)
 flds 0(%ebx)
 fadds 12(%ebx)
 fmuls 32(%ebx)
 fstps 96(%ebx)
 flds 4(%ebx)
 fadds 16(%ebx)
 fmuls 36(%ebx)
 fstps 100(%ebx)
 flds 8(%ebx)
 fadds 20(%ebx)
 fmuls 40(%ebx)
 fstps 104(%ebx)
 flds 12(%ebx)
 fadds 24(%ebx)
 fmuls 44(%ebx)
 fstps 108(%ebx)
 flds 16(%ebx)
 fadds 28(%ebx)
 fmuls 32(%ebx)
 fstps 112(%ebx)
 flds 20(%ebx)
 fadds 0(%ebx)
 fmuls 36(%ebx)
 fstps 116(%ebx)
 flds 24(%ebx)
 fadds 4(%ebx)
 fmuls 40(%ebx)
 fstps 120(%ebx)
 flds 28(%ebx)
 fadds 8(%ebx)
 fmuls 44(%ebx)
 fstps 124(%ebx)
 flds 0(%ebx)
 fadds 12(%ebx)
 fmuls 32(%ebx)
 fstps 64(%ebx)
 flds 4(%ebx)
 fadds 16(%ebx)
 fmuls 36(%ebx)
 fstps 68(%ebx)
 ret
 .org R - start + 256
