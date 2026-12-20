/* x87 differential test (boot sector, 386+ with FPU, real mode).
   For each of 8 control words (RC nearest/down/up/chop x PC 24/64 bits) it
   runs 3000 iterations of FADD/FSUB/FSUBR/FMUL/FDIV/FSQRT in register and
   memory forms, on operands from a 32-bit LCG, and stores every result
   (FST m32 and FSTP m64) into 2000:0000, wrapping at 64 KB, while XORing
   each stored dword into the checksum at 0000:0604. 0000:0600 = BEEFh when
   done. The results depend only on the arithmetic, not on timing, so they
   must be identical in every build that computes the same thing. */
        .intel_syntax noprefix
        .code16
        .text
        .globl _start
_start:
        cli
        xor     ax, ax
        mov     ds, ax
        mov     ss, ax
        mov     sp, 0x7c00
        mov     word ptr [0x600], 0
        mov     dword ptr [0x604], 0
        mov     dword ptr [0x620], 12345        /* LCG seed */
        mov     ax, 0x2000
        mov     es, ax
        xor     di, di
        fninit
        xor     bp, bp                          /* control word index 0..7 */
cwloop:
        mov     ax, bp
        and     ax, 3
        shl     ax, 10                          /* RC */
        or      ax, 0x007f                      /* all exceptions masked */
        test    bp, 4
        jz      pc24
        or      ax, 0x0300                      /* PC 64 bits */
pc24:
        mov     [0x610], ax
        fldcw   [0x610]
        mov     cx, 3000
iter:
        .att_syntax
        callw   lcg
        .intel_syntax noprefix
        fild    dword ptr [0x620]               /* a */
        .att_syntax
        callw   lcg
        .intel_syntax noprefix
        fild    dword ptr [0x620]               /* b, a */
        fld     st(1)                           /* a, b, a */
        fdiv    st, st(1)                       /* a/b */
        fadd    st, st(2)                       /* FADD reg */
        fsubr   st, st(1)                       /* FSUBR reg */
        fmul    st, st(2)                       /* FMUL reg */
        fst     dword ptr [0x630]               /* FST m32 */
        fsub    dword ptr [0x630]               /* FSUB m32: rounding residue */
        fadd    qword ptr [0x640]               /* FADD m64 (RC-dependent) */
        fmul    dword ptr [0x630]               /* FMUL m32 */
        fsubr   dword ptr [0x630]               /* FSUBR m32 */
        fimul   word ptr [0x620]                /* FIMUL m16 */
        fisub   dword ptr [0x622]               /* FISUB m32 */
        fst     qword ptr [0x640]
        fabs
        fsqrt                                   /* FSQRT */
        faddp   st(1), st                       /* FADDP */
        fmulp   st(1), st                       /* FMULP: one left */
        fst     dword ptr es:[di]
        mov     eax, es:[di]
        xor     [0x604], eax
        add     di, 4
        fstp    qword ptr es:[di]
        mov     eax, es:[di]
        xor     [0x604], eax
        mov     eax, es:[di + 4]
        xor     [0x604], eax
        add     di, 8
        loop    iter
        inc     bp
        cmp     bp, 8
        jb      cwloop
        mov     word ptr [0x600], 0xbeef
hang:
        hlt
        jmp     hang

lcg:
        mov     eax, [0x620]
        imul    eax, eax, 1103515245
        add     eax, 12345
        mov     [0x620], eax
        .att_syntax
        retw
        .intel_syntax noprefix

        .org    510
        .byte   0x55, 0xaa
