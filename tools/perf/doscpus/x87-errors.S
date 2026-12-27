# x87-errors.S: a DOS program that raises x87 errors on command and reports what the guest saw; make-disks.py puts it on the disks
# An x87 error waits until the next waiting x87 or MMX instruction, which then stops until IRQ 13's handler clears it. Here that
# instruction is met with the interrupt open, masked or late, alone and inside code the recompiler has compiled.
# Commands over COM1: <case><instr><warm, 4 hex digits>\n; each gives one line of answer. Q quits and writes C:\FERR.TXT.
#  warm: how often the code runs without an error first, so that it is compiled: 0040 = 64 times, 0000 = never
#  case: C the ordinary case: IRQ 13 open, its handler clears the error
#        D as C, but IF=0 at the error and at the call: for instr 7 and 8, STI right before the waiting instruction
#        A IRQ 13 masked, IF=1; the 5th timer tick clears the error
#        B IF=0, IRQ 13 masked: only the outside world (port F0h, NMI, reset) ends the wait
#        E IRQ 13 masked, IF=1; the 5th tick opens IRQ 13, whose handler clears the error
#        F IRQ 13 open, its handler returns without clearing; the 5th tick clears the error
#        G as C, but the error is loaded by FXRSTOR, which leaves FERR# low: the waiting instruction raises IRQ 13 itself
#        H as G with IRQ 13 masked; the 5th tick clears the error
#  instr: 0 FWAIT, 1 FLD1, 2 FADD m32, 3 PADDB mm0,mm0, 4 EMMS, 5 PADDB mm0,mem, 6 a longer run of code around FADD, 7 STI, FWAIT,
#         8 STI, FADD m32; the first of its block: 9 FWAIT, : FLD1, ; PADDB
#  answer: R <command> <timer ticks> <IRQ 13s> <IP, CS, flags at the first tick> <the same at IRQ 13> <x87 status> <CR0> <time, 2 words>
#          (IP counts from the waiting instruction)
# Assembled with TSC defined it times with RDTSC, without it with the 8254 timer, for CPUs that have no TSC.
.macro now
#ifdef TSC
  rdtsc
#else
  xor %ax,%ax
  out %al,$0x43
  in $0x40,%al
  xchg %al,%ah
  in $0x40,%al
  xchg %al,%ah
  cwtl
  xor %dx,%dx
#endif
.endm
.code16
.text
#define A(x) (x - start + 0x100)
.set V,0x3000
.set OLD8,V+0
.set OLD75,V+4
.set STATE,V+8
.set KASE,V+10
.set TICKS,V+12
.set N75,V+14
.set IP1,V+16
.set CS1,V+18
.set FL1,V+20
.set IP75,V+22
.set CS75,V+24
.set FL75,V+26
.set WARM,V+28
.set RTN,V+30
.set WPC,V+32
.set SWA,V+34
.set MA1,V+36
.set M21,V+38
.set T0,V+40
.set TD,V+44
.set LOGP,V+48
.set CWM,V+50
.set F1,V+52
.set BUF,V+64
.set Q1,V+128
.set FX,0x3200
.set LOG,0x4000
start:
  cld
  movw $LOG,LOGP
  movw $0,STATE
  movw $0x037b,CWM
  movl $0x3f800000,F1
  movl $0x01010101,Q1
  movl $0x01010101,Q1+4
  mov $0x3fb,%dx
  mov $0x80,%al
  out %al,%dx
  mov $0x3f8,%dx
  mov $1,%al
  out %al,%dx
  inc %dx
  mov $0,%al
  out %al,%dx
  mov $0x3fb,%dx
  mov $3,%al
  out %al,%dx
  inc %dx
  out %al,%dx
  mov $0x3fa,%dx       # FIFO on: a timer tick must not cost a character
  mov $7,%al
  out %al,%dx
  mov $0x3508,%ax
  int $0x21
  mov %bx,OLD8
  mov %es,OLD8+2
  mov $0x3575,%ax
  int $0x21
  mov %bx,OLD75
  mov %es,OLD75+2
  push %cs
  pop %es
  mov $A(tick),%dx
  mov $0x2508,%ax
  int $0x21
  mov $A(irq13),%dx
  mov $0x2575,%ax
  int $0x21
  mov $A(ready),%si
  call puts
main:
  mov $BUF,%di
1: call getc
  cmp $10,%al
  je 2f
  stosb
  jmp 1b
2: mov BUF,%al
  cmp $'Q',%al
  jne 3f
  jmp quit
3: call run
  jmp main

run:
  xor %ax,%ax
  mov $TICKS,%di
  mov $8,%cx
  rep stosw
  mov BUF,%al
  xor %ah,%ah
  mov %ax,KASE
  mov BUF+1,%bl
  sub $'0',%bl
  xor %bh,%bh
  shl $2,%bx
  mov A(table)(%bx),%ax
  mov %ax,RTN
  mov A(table)+2(%bx),%ax
  mov %ax,WPC
  mov $BUF+2,%si
  xor %bx,%bx
  mov $4,%cx
1: lodsb
  sub $'0',%al
  cmp $9,%al
  jbe 2f
  sub $7,%al
2: shl $4,%bx
  or %al,%bl
  loop 1b
  mov %bx,WARM
  in $0x21,%al
  mov %al,M21
  in $0xa1,%al
  mov %al,MA1
  # let the routine run without an error, so that its block is marked, compiled, run
  mov WARM,%cx
  jcxz 4f
3: push %cx
  fninit
  fldz
  fld1
  call *RTN
  pop %cx
  loop 3b
4: cli
  fninit
  in $0xa1,%al
  or $0x20,%al
  cmpb $'C',KASE
  je 5f
  cmpb $'D',KASE
  je 5f
  cmpb $'G',KASE
  je 5f
  cmpb $'F',KASE
  jne 6f
5: and $0xdf,%al
6: out %al,$0xa1
  in $0x21,%al
  and $0xfb,%al
  out %al,$0x21
  # start right after a timer tick
  sti
  hlt
  cli
  fldcw CWM
  fldz
  fld1
  fdiv %st(1),%st
  cmpb $'G',KASE
  jb 7f
  fxsave FX
  fnclex
  xor %al,%al
  out %al,$0xf0
  fxrstor FX
7: mov RTN,%bx
  movw $1,STATE
  now
  mov %eax,T0
  cmpb $'B',KASE
  je 7f
  cmpb $'D',KASE
  je 7f
  sti
7: nop
  call *%bx
  now
  cli
  sub T0,%eax
  mov %eax,TD
  movw $0,STATE
  fnstsw %ax
  mov %ax,SWA
  fnclex
  xor %al,%al
  out %al,$0xf0
  fninit
  mov M21,%al
  out %al,$0x21
  mov MA1,%al
  out %al,$0xa1
  sti
  # the answer: ticks n75 | frame of the 1st tick: ip-w cs-cs fl | of IRQ 13's | sw msw tsc
  mov $A(rs),%si
  call puts
  mov $BUF,%si
  mov $6,%cx
8: lodsb
  call putc
  loop 8b
  mov $' ',%al
  call putc
  mov TICKS,%ax
  call hex
  mov N75,%ax
  call hex
  mov IP1,%ax
  sub WPC,%ax
  call hex
  mov CS1,%ax
  mov %cs,%bx
  sub %bx,%ax
  call hex
  mov FL1,%ax
  call hex
  mov IP75,%ax
  sub WPC,%ax
  call hex
  mov CS75,%ax
  mov %cs,%bx
  sub %bx,%ax
  call hex
  mov FL75,%ax
  call hex
  mov SWA,%ax
  call hex
  smsw %ax
  call hex
  mov TD+2,%ax
  call hex
  mov TD,%ax
  call hex
  mov $A(crlf),%si
  call puts
  ret

quit:
  lds OLD8,%dx
  mov $0x2508,%ax
  int $0x21
  push %cs
  pop %ds
  lds OLD75,%dx
  mov $0x2575,%ax
  int $0x21
  push %cs
  pop %ds
  mov $0x3c00,%ax
  xor %cx,%cx
  mov $A(fname),%dx
  int $0x21
  mov %ax,%bx
  mov $0x4000,%ax
  mov $LOG,%dx
  mov LOGP,%cx
  sub %dx,%cx
  int $0x21
  mov $0x3e00,%ax
  int $0x21
  mov $A(bye),%si
  call puts
  mov $0x4c00,%ax
  int $0x21

tick:
  push %bp
  mov %sp,%bp
  push %ax
  cmpw $0,%cs:STATE
  je 9f
  incw %cs:TICKS
  cmpw $1,%cs:TICKS
  jne 1f
  mov 2(%bp),%ax
  mov %ax,%cs:IP1
  mov 4(%bp),%ax
  mov %ax,%cs:CS1
  mov 6(%bp),%ax
  mov %ax,%cs:FL1
1: cmpw $5,%cs:TICKS
  jne 9f
  cmpb $'E',%cs:KASE
  jne 2f
  in $0xa1,%al
  and $0xdf,%al
  out %al,$0xa1
  jmp 9f
2: fnclex
  xor %al,%al
  out %al,$0xf0
9: pop %ax
  pop %bp
  ljmp *%cs:OLD8

irq13:
  push %bp
  mov %sp,%bp
  push %ax
  incw %cs:N75
  mov 2(%bp),%ax
  mov %ax,%cs:IP75
  mov 4(%bp),%ax
  mov %ax,%cs:CS75
  mov 6(%bp),%ax
  mov %ax,%cs:FL75
  cmpb $'F',%cs:KASE
  je 1f
  fnclex
  xor %al,%al
  out %al,$0xf0
1: mov $0x20,%al
  out %al,$0xa0
  out %al,$0x20
  pop %ax
  pop %bp
  iret

hex:
  push %cx
  mov $4,%cx
1: rol $4,%ax
  push %ax
  and $15,%al
  add $'0',%al
  cmp $'9',%al
  jbe 2f
  add $7,%al
2: call putc
  pop %ax
  loop 1b
  mov $' ',%al
  call putc
  pop %cx
  ret
puts:
  lodsb
  test %al,%al
  jz 1f
  call putc
  jmp puts
1: ret
putc:
  push %dx
  push %bx
  push %ax
  mov LOGP,%bx
  mov %al,(%bx)
  incw LOGP
  mov %al,%dl
  mov $2,%ah
  int $0x21
  mov $0x3fd,%dx
1: in %dx,%al
  test $0x20,%al
  jz 1b
  pop %ax
  push %ax
  mov $0x3f8,%dx
  out %al,%dx
  pop %ax
  pop %bx
  pop %dx
  ret
getc:
  mov $0x3fd,%dx
1: in %dx,%al
  test $1,%al
  jz 1b
  mov $0x3f8,%dx
  in %dx,%al
  ret

ready: .asciz "FERR READY\r\n"
bye: .asciz "FERR DONE\r\n"
rs: .asciz "R "
crlf: .asciz "\r\n"
fname: .asciz "C:\\FERR.TXT"
.balign 4
table:
  .word A(r0),A(w0),A(r1),A(w1),A(r2),A(w2),A(r3),A(w3),A(r4),A(w4),A(r5),A(w5),A(r6),A(w6),A(r7),A(w7),A(r8),A(w8),A(w9),A(w9),A(w10),A(w10),A(w11),A(w11)

.balign 256
r0: nop
w0: fwait
  ret
.balign 64
r1: nop
w1: fld1
  ret
.balign 64
r2: nop
w2: fadds F1
  ret
.balign 64
r3: nop
w3: paddb %mm0,%mm0
  ret
.balign 64
r4: nop
w4: emms
  ret
.balign 64
r5: nop
w5: paddb Q1,%mm0
  ret
.balign 64
r6: mov $3,%ax
  add %ax,%ax
  mov %ax,%dx
w6: fadds F1
  fadds F1
  add %dx,%ax
  ret
.balign 64
r7: sti
w7: fwait
  ret
.balign 64
r8: sti
w8: fadds F1
  ret
.balign 64
w9: fwait
  nop
  ret
.balign 64
w10: fld1
  nop
  ret
.balign 64
w11: paddb %mm0,%mm0
  nop
  ret
