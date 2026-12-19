/* bootstub-rt-aarch64.S - the system registers written by the aarch64 bootstub
   (TinyCC has no mrs/msr for them); GNU as syntax, linked into the bootstub. */

        .text

.global __arch_write_mair
__arch_write_mair:
        msr     mair_el1, x0
        ret

.global __arch_write_tcr
__arch_write_tcr:
        msr     tcr_el1, x0
        ret

.global __arch_write_ttbr0
__arch_write_ttbr0:
        msr     ttbr0_el1, x0
        ret

.global __arch_write_ttbr1
__arch_write_ttbr1:
        msr     ttbr1_el1, x0
        ret

.global __arch_write_sctlr
__arch_write_sctlr:
        msr     sctlr_el1, x0
        ret

.global __arch_barrier_tlbi
__arch_barrier_tlbi:
        dsb     ishst
        tlbi    vmalle1is
        dsb     ish
        isb
        ret
