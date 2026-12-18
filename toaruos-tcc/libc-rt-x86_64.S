/* libc-rt-x86_64.S - x87 helpers and setjmp for the TinyCC libc build.
 * TinyCC does not accept GCC's x87 register constraints or naked functions.
 * The small C wrappers in the patched arch/x86_64/math.c call these routines;
 * double arguments and results otherwise use the normal SysV XMM0/XMM1 ABI.
 */

.macro FUNC name
.globl \name
.type \name, @function
\name:
.endm

.section .text

/* Round toward nearest, like the original frndint sequence in floor(). */
FUNC __tcc_x87_round
    sub $24, %rsp
    movsd %xmm0, (%rsp)
    fldl (%rsp)
    frndint
    fstpl (%rsp)
    movsd (%rsp), %xmm0
    add $24, %rsp
    ret

FUNC __tcc_x87_pow
    sub $40, %rsp
    movsd %xmm0, 0(%rsp)            /* x */
    movsd %xmm1, 8(%rsp)            /* y */
    fldl 8(%rsp)                    /* st1 = y */
    fldl 0(%rsp)                    /* st0 = x */
    fyl2x
    fld %st(0)
    frndint
    fsub %st(0), %st(1)
    fxch %st(1)
    fchs
    f2xm1
    fld1
    faddp %st(0), %st(1)
    fxch %st(1)
    fld1
    fscale
    fstp %st(1)
    fmulp %st(0), %st(1)
    fstpl 16(%rsp)
    movsd 16(%rsp), %xmm0
    add $40, %rsp
    ret

FUNC __tcc_x87_fmod
    sub $24, %rsp
    movsd %xmm0, 0(%rsp)            /* x */
    movsd %xmm1, 8(%rsp)            /* y */
    fldl 8(%rsp)
    fldl 0(%rsp)                    /* st0 = x, st1 = y */
.Lfmod_rem:
    fprem
    fnstsw %ax
    sahf
    jp .Lfmod_rem
    fstpl 16(%rsp)
    fstp %st(0)                     /* discard y */
    movsd 16(%rsp), %xmm0
    add $24, %rsp
    ret

FUNC __tcc_x87_tan
    sub $40, %rsp
    movsd %xmm0, 0(%rsp)
    fldl 0(%rsp)
    fptan
    fstpl 8(%rsp)                   /* discard the 1.0 pushed by fptan */
    fstpl 16(%rsp)
    movsd 16(%rsp), %xmm0
    add $40, %rsp
    ret

FUNC __tcc_x87_atan2
    sub $24, %rsp
    movsd %xmm0, 0(%rsp)            /* y */
    movsd %xmm1, 8(%rsp)            /* x */
    fldl 8(%rsp)
    fldl 0(%rsp)                    /* st0 = y, st1 = x */
    fpatan
    fstpl 16(%rsp)
    movsd 16(%rsp), %xmm0
    add $24, %rsp
    ret

FUNC __tcc_sse_sqrt
    sqrtsd %xmm0, %xmm0
    ret

/* jmp_buf: rsp, rbp, return address, rbx, r12, r13, r14, r15. */
FUNC setjmp
    leaq 8(%rsp), %rax
    movq %rax, 0(%rdi)
    movq %rbp, 8(%rdi)
    movq (%rsp), %rax
    movq %rax, 16(%rdi)
    movq %rbx, 24(%rdi)
    movq %r12, 32(%rdi)
    movq %r13, 40(%rdi)
    movq %r14, 48(%rdi)
    movq %r15, 56(%rdi)
    xor %eax, %eax
    ret

FUNC longjmp
    movq 0(%rdi), %rsp
    movq 8(%rdi), %rbp
    movq 24(%rdi), %rbx
    movq 32(%rdi), %r12
    movq 40(%rdi), %r13
    movq 48(%rdi), %r14
    movq 56(%rdi), %r15
    movq %rsi, %rax
    jmp *16(%rdi)

/* GCC-compatible builtins which this TinyCC emits as external calls. */
FUNC __builtin_inf
    movabs $0x7ff0000000000000, %rax
    movq %rax, %xmm0
    ret

FUNC __builtin_inff
    mov $0x7f800000, %eax
    movd %eax, %xmm0
    ret

FUNC __builtin_nanf
    mov $0x7fc00000, %eax
    movd %eax, %xmm0
    ret

FUNC __builtin_fabs
    movabs $0x7fffffffffffffff, %rax
    movq %rax, %xmm1
    andpd %xmm1, %xmm0
    ret

FUNC __builtin_sqrt
    sqrtsd %xmm0, %xmm0
    ret

FUNC __builtin_floor
    jmp floor

/* GCC-compatible spinlock builtins used by ToaruOS pthreads and libraries. */
FUNC __sync_lock_test_and_set
    mov %esi, %eax
    xchg %eax, (%rdi)
    ret

FUNC __sync_lock_release
    movl $0, (%rdi)
    ret

.section .note.GNU-stack,"",@progbits
