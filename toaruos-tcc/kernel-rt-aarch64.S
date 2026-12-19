/* kernel-rt-aarch64.S - the inline assembly and the words that the aarch64 TinyCC
   does not read, as functions in the syntax of GNU as (aarch64-linux-gnu-as).
   Replaces (patch-kernel-arm64.py) the gcc inline assembly of the aarch64 kernel,
   the __sync_* builtins and the builtins TCC does not have (__builtin_clzl).
   The kernel itself is compiled by the cross TinyCC (aarch64-toaru-tcc). */

        .text

/* ---- system registers ---- */

.macro MRS_FN name, reg
        .global \name
\name:
        mrs     x0, \reg
        ret
.endm

.macro MSR_FN name, reg
        .global \name
\name:
        msr     \reg, x0
        ret
.endm

MRS_FN  __arch_get_tpidr_el1, tpidr_el1
MSR_FN  __arch_set_tpidr_el1, tpidr_el1
MRS_FN  __arch_get_tpidr_el0, tpidr_el0
MSR_FN  __arch_set_tpidr_el0, tpidr_el0
MRS_FN  __arch_read_cntpct, cntpct_el0
MRS_FN  __arch_read_cntfrq, cntfrq_el0
MRS_FN  __arch_read_esr, esr_el1
MRS_FN  __arch_read_far, far_el1
MRS_FN  __arch_read_elr, elr_el1
MRS_FN  __arch_read_spsr, spsr_el1
MRS_FN  __arch_read_mdscr, mdscr_el1
MRS_FN  __arch_read_cpacr, cpacr_el1
MRS_FN  __arch_read_cntkctl, cntkctl_el1
MRS_FN  __arch_read_mair, mair_el1
MRS_FN  __arch_read_tcr, tcr_el1
MRS_FN  __arch_read_sctlr, sctlr_el1
MRS_FN  __arch_read_vbar, vbar_el1
MRS_FN  __arch_read_midr, midr_el1

MSR_FN  __arch_write_elr, elr_el1
MSR_FN  __arch_write_spsr, spsr_el1
MSR_FN  __arch_write_sp_el0, sp_el0
MSR_FN  __arch_write_mdscr, mdscr_el1
MSR_FN  __arch_write_cpacr, cpacr_el1
MSR_FN  __arch_write_cntkctl, cntkctl_el1
MSR_FN  __arch_write_mair, mair_el1
MSR_FN  __arch_write_ttbr0, ttbr0_el1
MSR_FN  __arch_write_ttbr1, ttbr1_el1
MSR_FN  __arch_write_tcr, tcr_el1
MSR_FN  __arch_write_sctlr, sctlr_el1
MSR_FN  __arch_write_vbar, vbar_el1

.global __arch_irq_disable
__arch_irq_disable:
        msr     daifset, #0xf
        ret

/* the one-shot timer tick of main.c: set_tick() */
.global __arch_timer_set_tick
__arch_timer_set_tick:
        mrs     x0, cntfrq_el0
        mov     x1, #100
        udiv    x0, x0, x1
        msr     cntv_tval_el0, x0
        mov     x0, #1
        msr     cntv_ctl_el0, x0
        ret

/* ---- barriers, cache and TLB ---- */

.global __arch_barrier_tlbi
__arch_barrier_tlbi:
        dsb     ishst
        tlbi    vmalle1is
        dsb     ish
        isb
        ret

.global __arch_dmb_sy_isb
__arch_dmb_sy_isb:
        dmb     sy
        isb
        ret

.global __arch_dc_cvau
__arch_dc_cvau:
        dc      cvau, x0
        ret

.global __arch_dc_cvac
__arch_dc_cvac:
        dc      cvac, x0
        ret

.global __arch_dc_civac
__arch_dc_civac:
        dc      civac, x0
        ret

.global __arch_dc_ivac
__arch_dc_ivac:
        dc      ivac, x0
        ret

.global __arch_ic_ivau
__arch_ic_ivau:
        ic      ivau, x0
        ret

.global __arch_dc_ivac_dsb_sy
__arch_dc_ivac_dsb_sy:
        dc      ivac, x0
        dsb     sy
        ret

.global __arch_dc_civac_dsb_sy
__arch_dc_civac_dsb_sy:
        dc      civac, x0
        dsb     sy
        ret

.global __arch_isb_dsb_sy
__arch_isb_dsb_sy:
        isb
        dsb     sy
        ret

.global __arch_rpi_wake
__arch_rpi_wake:
        dmb     sy
        isb
        dc      cvac, x0
        isb
        sev
        ret

/* ---- FPU save/restore (q0..q31 in fp_regs, fpcr/fpsr) ---- */

.global __arch_fpu_save
__arch_fpu_save:
        stp     q0,  q1,  [x0, #0]
        stp     q2,  q3,  [x0, #32]
        stp     q4,  q5,  [x0, #64]
        stp     q6,  q7,  [x0, #96]
        stp     q8,  q9,  [x0, #128]
        stp     q10, q11, [x0, #160]
        stp     q12, q13, [x0, #192]
        stp     q14, q15, [x0, #224]
        stp     q16, q17, [x0, #256]
        stp     q18, q19, [x0, #288]
        stp     q20, q21, [x0, #320]
        stp     q22, q23, [x0, #352]
        stp     q24, q25, [x0, #384]
        stp     q26, q27, [x0, #416]
        stp     q28, q29, [x0, #448]
        stp     q30, q31, [x0, #480]
        mrs     x3, fpcr
        str     x3, [x1]
        mrs     x3, fpsr
        str     x3, [x2]
        ret

.global __arch_fpu_restore
__arch_fpu_restore:
        ldp     q0,  q1,  [x0, #0]
        ldp     q2,  q3,  [x0, #32]
        ldp     q4,  q5,  [x0, #64]
        ldp     q6,  q7,  [x0, #96]
        ldp     q8,  q9,  [x0, #128]
        ldp     q10, q11, [x0, #160]
        ldp     q12, q13, [x0, #192]
        ldp     q14, q15, [x0, #224]
        ldp     q16, q17, [x0, #256]
        ldp     q18, q19, [x0, #288]
        ldp     q20, q21, [x0, #320]
        ldp     q22, q23, [x0, #352]
        ldp     q24, q25, [x0, #384]
        ldp     q26, q27, [x0, #416]
        ldp     q28, q29, [x0, #448]
        ldp     q30, q31, [x0, #480]
        msr     fpcr, x1
        msr     fpsr, x2
        ret

/* ---- enter user mode (arch_enter_user / arch_enter_signal_handler) ----
   arguments per AAPCS64: x0 elr, x1 sp_el0, x2 spsr, x3 x0, x4 x1,
   x5 x2, x6 x30, x7 kernel sp */
.global __arch_eret_user
__arch_eret_user:
        msr     elr_el1, x0
        msr     sp_el0, x1
        msr     spsr_el1, x2
        mov     sp, x7
        mov     x30, x6
        mov     x2, x5
        mov     x1, x4
        mov     x0, x3
        eret

.global __arch_psci_reset
__arch_psci_reset:
        ldr     x0, =0x84000009
        mov     x1, xzr
        hvc     #0
        ret

.global __arch_semihost_exit
__arch_semihost_exit:
        mov     x1, x0
        mov     w0, #0x18
        hlt     #0xF000
        ret

.global __arch_psci_cpu_on
__arch_psci_cpu_on:
        hvc     #0
        ret

/* ---- architecture-specific helpers of arch.c ---- */

.global arch_enter_tasklet
arch_enter_tasklet:
        ldp     x0, x1, [sp], #16
        br      x1

.global __arch_spin_lock_acquire
__arch_spin_lock_acquire:
        sevl
1:      wfe
2:      ldaxr   w2, [x0]
        cbnz    w2, 1b
        stxr    w2, w1, [x0]
        cbnz    w2, 2b
        ret

.global __arch_atomic_store_release
__arch_atomic_store_release:
        stlr    w1, [x0]
        ret

/* ---- the sync builtins of gcc (spinlock.h, process.c, mmu.c, ...) ---- */

.global __sync_lock_test_and_set
__sync_lock_test_and_set:
        mov     w2, w1
1:      ldaxr   w3, [x0]
        stlxr   w4, w2, [x0]
        cbnz    w4, 1b
        mov     w0, w3
        ret

.global __sync_lock_release
__sync_lock_release:
        stlr    wzr, [x0]
        ret

.global __sync_or_and_fetch
__sync_or_and_fetch:
1:      ldaxr   w2, [x0]
        orr     w2, w2, w1
        stlxr   w3, w2, [x0]
        cbnz    w3, 1b
        mov     w0, w2
        ret

.global __sync_and_and_fetch
__sync_and_and_fetch:
1:      ldaxr   w2, [x0]
        and     w2, w2, w1
        stlxr   w3, w2, [x0]
        cbnz    w3, 1b
        mov     w0, w2
        ret

.global __sync_fetch_and_add
__sync_fetch_and_add:
1:      ldaxr   w2, [x0]
        add     w3, w2, w1
        stlxr   w4, w3, [x0]
        cbnz    w4, 1b
        mov     w0, w2
        ret

.global __builtin_clzl
__builtin_clzl:
        clz     x0, x0
        ret

/* ---- the secondary CPU startup code of smp.c ---- */

.global smp_bootstrap
smp_bootstrap:
        mov     x3, x0
        mrs     x9, cpacr_el1
        orr     x9, x9, #(3 << 20)
        msr     cpacr_el1, x9
        isb
        ldr     x0, aarch64_ttbr1
        msr     ttbr1_el1, x0
        ldr     x0, aarch64_stack
        mov     sp, x0
        ldr     x0, aarch64_ttbr0
        msr     ttbr0_el1, x0
        dsb     ishst
        tlbi    vmalle1is
        dsb     ish
        isb
        ldr     x0, aarch64_vbar
        msr     vbar_el1, x0
        ldr     x0, aarch64_mair
        msr     mair_el1, x0
        ldr     x0, aarch64_tcr
        msr     tcr_el1, x0
        ldr     x0, aarch64_sctlr
        ldr     x1, aarch64_jmp_target
        msr     sctlr_el1, x0
        isb
        mov     x0, x3
        br      x1

.global rpi_smp_exit_el2
rpi_smp_exit_el2:
        ldr     x0, =0x1004
        mrs     x1, sctlr_el2
        orr     x1, x1, x0
        msr     sctlr_el2, x1
        ldr     x0, =0x30d01804
        msr     sctlr_el1, x0
        ldr     x0, =0x80000000
        msr     hcr_el2, x0
        ldr     x0, =0x3c5
        msr     spsr_el2, x0
        adr     x0, smp_bootstrap
        msr     elr_el2, x0
        mov     x0, x6
        eret
