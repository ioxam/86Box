/* registers.h: calls the generated code with random values in every register it may not rely on, and checks afterwards
   that it gave back the ones it has to keep. A pixel comparison alone does not see a register that is not saved. */

typedef struct regs_t {
    uint64_t fn;           /*    0 */
    uint64_t arg[4];       /*    8 */
    uint64_t sp[2];        /*   40: stack pointer before and after */
    uint64_t unused;
    uint64_t vec[32][2];   /*   64: before the call */
    uint64_t gpr[32];      /*  576 */
    uint64_t vec2[32][2];  /*  832: after it */
    uint64_t gpr2[32];     /* 1344 */
} regs_t;

/* Names an assembler label the same way on both systems. */
void call_with_regs(regs_t *r) __asm__("voodoo_call_with_regs");

#if defined(__aarch64__)
#    define FIRST_KEPT_VEC 8 /* only the low half of v8-v15 */
#    define LAST_KEPT_VEC  15
#    define KEPT_VEC_WORDS 1
#    define KEPT_GPR       0x1ff80000u /* x19-x28; x29 and the return through x30 would crash */
#    define VEC_NAME       "v"
#    define NAMED_GPR      0
static const char *gpr_name(int i) { (void) i; return "x"; }
__asm__(".text\n .p2align 2\n .globl voodoo_call_with_regs\n"
        "voodoo_call_with_regs:\n"
        " stp x29, x30, [sp, #-176]!\n mov x29, sp\n"
        " stp x19, x20, [sp, #16]\n stp x21, x22, [sp, #32]\n stp x23, x24, [sp, #48]\n stp x25, x26, [sp, #64]\n stp x27, x28, [sp, #80]\n"
        " stp d8, d9, [sp, #96]\n stp d10, d11, [sp, #112]\n stp d12, d13, [sp, #128]\n stp d14, d15, [sp, #144]\n"
        " str x0, [sp, #160]\n"
        " mov x16, sp\n str x16, [x0, #40]\n"
        " add x17, x0, #64\n"
        " ldp q0, q1, [x17]\n ldp q2, q3, [x17, #32]\n ldp q4, q5, [x17, #64]\n ldp q6, q7, [x17, #96]\n"
        " ldp q8, q9, [x17, #128]\n ldp q10, q11, [x17, #160]\n ldp q12, q13, [x17, #192]\n ldp q14, q15, [x17, #224]\n"
        " ldp q16, q17, [x17, #256]\n ldp q18, q19, [x17, #288]\n ldp q20, q21, [x17, #320]\n ldp q22, q23, [x17, #352]\n"
        " ldp q24, q25, [x17, #384]\n ldp q26, q27, [x17, #416]\n ldp q28, q29, [x17, #448]\n ldp q30, q31, [x17, #480]\n"
        " ldr x16, [x0]\n"
        " add x17, x0, #576\n"
        " ldp x4, x5, [x17, #32]\n ldp x6, x7, [x17, #48]\n ldp x8, x9, [x17, #64]\n ldp x10, x11, [x17, #80]\n"
        " ldp x12, x13, [x17, #96]\n ldp x14, x15, [x17, #112]\n"
        " ldp x19, x20, [x17, #152]\n ldp x21, x22, [x17, #168]\n ldp x23, x24, [x17, #184]\n ldp x25, x26, [x17, #200]\n ldp x27, x28, [x17, #216]\n"
        " ldr x17, [x17, #136]\n"
        " ldp x2, x3, [x0, #24]\n ldp x0, x1, [x0, #8]\n"
        " blr x16\n"
        " ldr x0, [x29, #160]\n"
        " mov x16, sp\n str x16, [x0, #48]\n"
        " add x17, x0, #1344\n"
        " stp x19, x20, [x17, #152]\n stp x21, x22, [x17, #168]\n stp x23, x24, [x17, #184]\n stp x25, x26, [x17, #200]\n stp x27, x28, [x17, #216]\n"
        " add x17, x0, #832\n"
        " stp q8, q9, [x17, #128]\n stp q10, q11, [x17, #160]\n stp q12, q13, [x17, #192]\n stp q14, q15, [x17, #224]\n"
        " mov sp, x29\n"
        " ldp x19, x20, [sp, #16]\n ldp x21, x22, [sp, #32]\n ldp x23, x24, [sp, #48]\n ldp x25, x26, [sp, #64]\n ldp x27, x28, [sp, #80]\n"
        " ldp d8, d9, [sp, #96]\n ldp d10, d11, [sp, #112]\n ldp d12, d13, [sp, #128]\n ldp d14, d15, [sp, #144]\n"
        " ldp x29, x30, [sp], #176\n ret\n");
#else
/* gpr[]: rax rcx rdx rbx rsp rbp rsi rdi r8-r15 */
#    define VEC_NAME       "xmm"
#    define NAMED_GPR      16
static const char *
gpr_name(int i)
{
    static const char *const name[16] = { "rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15" };
    return name[i & 15];
}
#    define FIRST_KEPT_VEC 6
#    define KEPT_VEC_WORDS 2
#    ifdef CHECK_WINDOWS
#        define LAST_KEPT_VEC 15
#        define KEPT_GPR      0xf0e8u /* rbx rbp rsi rdi r12-r15 */
#        define LOAD_ARGS                                                                      \
            " mov 624(%rax), %rsi\n mov 632(%rax), %rdi\n mov 656(%rax), %r10\n"               \
            " mov 8(%rax), %rcx\n mov 16(%rax), %rdx\n mov 24(%rax), %r8\n mov 32(%rax), %r9\n"
#    else
#        define LAST_KEPT_VEC 5 /* none */
#        define KEPT_GPR      0xf028u /* rbx rbp r12-r15 */
#        define LOAD_ARGS                                                                      \
            " mov 640(%rax), %r8\n mov 648(%rax), %r9\n mov 656(%rax), %r10\n"                 \
            " mov 8(%rax), %rdi\n mov 16(%rax), %rsi\n mov 24(%rax), %rdx\n mov 32(%rax), %rcx\n"
#    endif
__asm__(".text\n .globl voodoo_call_with_regs\n"
        "voodoo_call_with_regs:\n"
        " push %rbp\n push %rbx\n push %r12\n push %r13\n push %r14\n push %r15\n"
        " sub $56, %rsp\n mov %rdi, 40(%rsp)\n mov %rdi, %rax\n mov %rsp, 40(%rax)\n" /* 32 bytes at rsp: Windows wants them */
        " movdqu 64(%rax), %xmm0\n movdqu 80(%rax), %xmm1\n movdqu 96(%rax), %xmm2\n movdqu 112(%rax), %xmm3\n"
        " movdqu 128(%rax), %xmm4\n movdqu 144(%rax), %xmm5\n movdqu 160(%rax), %xmm6\n movdqu 176(%rax), %xmm7\n"
        " movdqu 192(%rax), %xmm8\n movdqu 208(%rax), %xmm9\n movdqu 224(%rax), %xmm10\n movdqu 240(%rax), %xmm11\n"
        " movdqu 256(%rax), %xmm12\n movdqu 272(%rax), %xmm13\n movdqu 288(%rax), %xmm14\n movdqu 304(%rax), %xmm15\n"
        " mov 600(%rax), %rbx\n mov 616(%rax), %rbp\n mov 664(%rax), %r11\n"
        " mov 672(%rax), %r12\n mov 680(%rax), %r13\n mov 688(%rax), %r14\n mov 696(%rax), %r15\n" LOAD_ARGS
        " call *(%rax)\n"
        " mov 40(%rsp), %rax\n mov %rsp, 48(%rax)\n"
        " mov %rbx, 1368(%rax)\n mov %rbp, 1384(%rax)\n mov %rsi, 1392(%rax)\n mov %rdi, 1400(%rax)\n"
        " mov %r12, 1440(%rax)\n mov %r13, 1448(%rax)\n mov %r14, 1456(%rax)\n mov %r15, 1464(%rax)\n"
        " movdqu %xmm6, 928(%rax)\n movdqu %xmm7, 944(%rax)\n movdqu %xmm8, 960(%rax)\n movdqu %xmm9, 976(%rax)\n movdqu %xmm10, 992(%rax)\n"
        " movdqu %xmm11, 1008(%rax)\n movdqu %xmm12, 1024(%rax)\n movdqu %xmm13, 1040(%rax)\n movdqu %xmm14, 1056(%rax)\n movdqu %xmm15, 1072(%rax)\n"
        " add $56, %rsp\n pop %r15\n pop %r14\n pop %r13\n pop %r12\n pop %rbx\n pop %rbp\n ret\n");
#endif

static uint64_t checked_random = 1;
static long     checked_calls, checked_lost;

/* number < 0: the name says it all */
static void
register_lost(const char *name, int number)
{
    if (checked_lost++ >= 5)
        return;
    if (number < 0)
        printf("REGISTER not kept: %s\n", name);
    else
        printf("REGISTER not kept: %s%d\n", name, number);
}

static void
checked_call(void *fn, void *state, void *params, int x, int real_y)
{
    regs_t r;

    r.fn     = (uintptr_t) fn;
    r.arg[0] = (uintptr_t) state;
    r.arg[1] = (uintptr_t) params;
    r.arg[2] = (uint32_t) x;
    r.arg[3] = (uint32_t) real_y;
    for (uint64_t *q = r.vec[0]; q < r.gpr + 32; q++) {
        checked_random ^= checked_random << 13;
        checked_random ^= checked_random >> 7;
        checked_random ^= checked_random << 17;
        *q = checked_random * 0x2545F4914F6CDD1DULL;
    }
    call_with_regs(&r);
    checked_calls++;
    if (r.sp[0] != r.sp[1])
        register_lost("stack pointer", -1);
    for (int i = 0; i < 32; i++)
        if (((KEPT_GPR >> i) & 1) && r.gpr[i] != r.gpr2[i])
            register_lost(gpr_name(i), i < NAMED_GPR ? -1 : i);
    for (int i = FIRST_KEPT_VEC; i <= LAST_KEPT_VEC; i++)
        if (memcmp(r.vec[i], r.vec2[i], KEPT_VEC_WORDS * 8))
            register_lost(VEC_NAME, i);
}
