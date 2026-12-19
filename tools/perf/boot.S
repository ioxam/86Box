/* 86Box CPU benchmark guest: a boot sector that loops forever over a fixed
   mix of work. 16-bit instructions only, so the same bytes run on a 286
   (interpreter) and a Pentium (dynamic recompiler).
   0000:0600 counts finished outer iterations: equal counts for equal
   emulated time prove two builds ran identical guest work. */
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
        mov     word ptr [0x602], 0

outer:
        /* 1. ALU: multiply, divide, shifts, logic */
        mov     cx, 3000
        mov     ax, 1
        mov     bx, 3
alu:
        mul     bx
        add     ax, cx
        xor     bx, ax
        rol     bx, 3
        or      bx, 1
        mov     si, ax
        xor     dx, dx
        mov     di, 7
        div     di
        add     ax, si
        loop    alu

        /* 2. Block memory: fill and copy in segment 1000h */
        push    ds
        mov     ax, 0x1000
        mov     ds, ax
        mov     es, ax
        cld
        xor     di, di
        mov     cx, 8192
        mov     ax, 0x1234
        rep     stosw
        xor     si, si
        mov     di, 0x4000
        mov     cx, 8192
        rep     movsw

        /* 3. Sequential reads */
        xor     si, si
        mov     cx, 4096
        xor     bx, bx
sum:
        lodsw
        add     bx, ax
        loop    sum

        /* 4. Scattered read-modify-write (LCG addresses) */
        mov     cx, 4000
        mov     ax, 12345
rnd:
        mov     dx, 25173
        mul     dx
        add     ax, 13849
        mov     si, ax
        and     si, 0x7ffe
        add     [si], ax
        mov     dx, [si]
        xor     [si + 2], dx
        loop    rnd
        pop     ds

        /* 5. Calls, returns, data-dependent branches */
        mov     cx, 3000
calls:
        .att_syntax
        callw   fn
        .intel_syntax noprefix
        loop    calls

        inc     word ptr [0x600]
        jmp     outer

fn:
        test    cx, 1
        jz      even
        add     [0x602], cx
        .att_syntax
        retw
        .intel_syntax noprefix
even:
        sub     [0x602], cx
        .att_syntax
        retw
        .intel_syntax noprefix

        .org    510
        .byte   0x55, 0xaa
