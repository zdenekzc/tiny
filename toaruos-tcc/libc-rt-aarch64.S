/* libc-rt-aarch64.S - ARM64 libc helpers assembled with GNU as.
 * setjmp/longjmp come from ToaruOS libc/arch/aarch64/setjmp.c; sqrt uses the
 * same fsqrt instruction as bad.c. TinyCC emits the C around these helpers. */

        .text

.global setjmp
.type setjmp,%function
setjmp:
        mov     x2, sp
        str     x2, [x0]
        stp     x19, x20, [x0, (2 * 16)]
        stp     x21, x22, [x0, (3 * 16)]
        stp     x23, x24, [x0, (4 * 16)]
        stp     x25, x26, [x0, (5 * 16)]
        stp     x27, x28, [x0, (6 * 16)]
        stp     x29, x30, [x0, (1 * 16)]
        mov     x0, 0
        ret

.global longjmp
.type longjmp,%function
longjmp:
        ldr     x2, [x0]
        ldp     x19, x20, [x0, (2 * 16)]
        ldp     x21, x22, [x0, (3 * 16)]
        ldp     x23, x24, [x0, (4 * 16)]
        ldp     x25, x26, [x0, (5 * 16)]
        ldp     x27, x28, [x0, (6 * 16)]
        ldp     x29, x30, [x0, (1 * 16)]
        mov     sp, x2
        mov     x0, x1
        ret

.global __tcc_a64_sqrt
.type __tcc_a64_sqrt,%function
__tcc_a64_sqrt:
        fsqrt   d0, d0
        ret

.global __builtin_inf
.type __builtin_inf,%function
__builtin_inf:
        movz    x0, #0x7ff0
        lsl     x0, x0, #48
        fmov    d0, x0
        ret

.global __builtin_inff
.type __builtin_inff,%function
__builtin_inff:
        movz    w0, #0x7f80
        lsl     w0, w0, #16
        fmov    s0, w0
        ret

.global __builtin_fabs
.type __builtin_fabs,%function
__builtin_fabs:
        fabs    d0, d0
        ret

.global __sync_synchronize
.type __sync_synchronize,%function
__sync_synchronize:
        dmb     sy
        ret

.global __sync_lock_test_and_set
.type __sync_lock_test_and_set,%function
__sync_lock_test_and_set:
        mov     x1, x0
        mov     w0, w1
        b       __aarch64_swp4_acq

.global __sync_lock_release
.type __sync_lock_release,%function
__sync_lock_release:
        stlr    wzr, [x0]
        ret

        .section .note.GNU-stack,"",%progbits
