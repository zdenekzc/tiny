#!/usr/bin/env python3
"""patch-kernel-arm64.py - the aarch64 kernel of ToaruOS 2.3.2 for the cross TinyCC:
the inline assembly (system registers, tlbi, dc/ic, register variables) replaced by
calls of kernel-rt-aarch64.S (GNU as), this_core through TPIDR_EL1, limits.h with
values, COMPILER_VERSION.  The experiment "ToaruOS for ARM64 by TinyCC"
(toaruos-tcc/README.md).

    python3 patch-kernel-arm64.py [SRC]   default: _build/toaru-kernel-arm64/src
                                          (a copy of _import/download/toaruos-src)
"""
import os, re, sys

SRC = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "_build/toaru-kernel-arm64/src")

if "__arch_get_tpidr_el1" in open(os.path.join(SRC, "base/usr/include/kernel/process.h"),
                                   encoding="utf-8", errors="replace").read():
    sys.exit("patch-kernel-arm64.py: %s already patched (a fresh copy of _import/download/toaruos-src)" % SRC)

DECL = """/* toaruos-tcc: helpers of kernel-rt-aarch64.S (GNU as) */
extern unsigned long __arch_get_tpidr_el1 (void);
extern void __arch_set_tpidr_el1 (unsigned long);
extern unsigned long __arch_get_tpidr_el0 (void);
extern void __arch_set_tpidr_el0 (unsigned long);
extern unsigned long __arch_read_cntpct (void);
extern unsigned long __arch_read_cntfrq (void);
extern void __arch_timer_set_tick (void);
extern void __arch_irq_disable (void);
extern unsigned long __arch_read_esr (void);
extern unsigned long __arch_read_far (void);
extern unsigned long __arch_read_elr (void);
extern unsigned long __arch_read_spsr (void);
extern unsigned long __arch_read_mdscr (void);
extern unsigned long __arch_read_cpacr (void);
extern unsigned long __arch_read_cntkctl (void);
extern unsigned long __arch_read_mair (void);
extern unsigned long __arch_read_tcr (void);
extern unsigned long __arch_read_sctlr (void);
extern unsigned long __arch_read_vbar (void);
extern unsigned long __arch_read_midr (void);
extern void __arch_write_elr (unsigned long);
extern void __arch_write_spsr (unsigned long);
extern void __arch_write_sp_el0 (unsigned long);
extern void __arch_write_mdscr (unsigned long);
extern void __arch_write_cpacr (unsigned long);
extern void __arch_write_cntkctl (unsigned long);
extern void __arch_write_mair (unsigned long);
extern void __arch_write_ttbr0 (unsigned long);
extern void __arch_write_ttbr1 (unsigned long);
extern void __arch_write_tcr (unsigned long);
extern void __arch_write_sctlr (unsigned long);
extern void __arch_write_vbar (unsigned long);
extern void __arch_barrier_tlbi (void);
extern void __arch_dmb_sy_isb (void);
extern void __arch_isb_dsb_sy (void);
extern void __arch_dc_cvau (unsigned long);
extern void __arch_dc_cvac (unsigned long);
extern void __arch_dc_civac (unsigned long);
extern void __arch_dc_ivac (unsigned long);
extern void __arch_ic_ivau (unsigned long);
extern void __arch_dc_ivac_dsb_sy (unsigned long);
extern void __arch_dc_civac_dsb_sy (unsigned long);
extern void __arch_rpi_wake (unsigned long);
extern void __arch_fpu_save (void *, unsigned long *, unsigned long *);
extern void __arch_fpu_restore (void *, unsigned long, unsigned long);
extern void __arch_eret_user (unsigned long, unsigned long, unsigned long,
                              unsigned long, unsigned long, unsigned long,
                              unsigned long, unsigned long);
extern void __arch_psci_reset (void);
extern void __arch_semihost_exit (unsigned long);
extern unsigned long __arch_psci_cpu_on (unsigned long, unsigned long,
                                         unsigned long, unsigned long);
extern void __arch_spin_lock_acquire (void *, unsigned long);
extern void __arch_atomic_store_release (void *, unsigned long);
extern int __sync_lock_test_and_set (void *, int);
extern void __sync_lock_release (void *);
extern int __sync_or_and_fetch (void *, int);
extern int __sync_and_and_fetch (void *, int);
extern int __sync_fetch_and_add (void *, int);"""

DECL_BOOT = """/* toaruos-tcc: helpers of bootstub-rt-aarch64.S */
extern void __arch_write_mair (unsigned long);
extern void __arch_write_tcr (unsigned long);
extern void __arch_write_ttbr0 (unsigned long);
extern void __arch_write_ttbr1 (unsigned long);
extern void __arch_write_sctlr (unsigned long);
extern void __arch_barrier_tlbi (void);"""


def patch(rel, old, new, count=1, regex=False):
    p = os.path.join(SRC, rel)
    s = open(p, encoding="utf-8", errors="replace").read()
    if regex:
        n = len(re.findall(old, s, re.S))
        if n < count:
            sys.exit("patch-kernel-arm64.py: %s: pattern not found (%d of %d):\n%s"
                     % (rel, n, count, old[:300]))
        s2 = re.sub(old, new, s, count=count, flags=re.S)
    else:
        n = s.count(old)
        if n < count:
            sys.exit("patch-kernel-arm64.py: %s: pattern not found (%d of %d):\n%s"
                     % (rel, n, count, old[:300]))
        s2 = s.replace(old, new, count)
    open(p, "w").write(s2)
    print("  %-38s %d x" % (rel, count))


def add_decl(rel, decl=DECL):
    p = os.path.join(SRC, rel)
    s = open(p, encoding="utf-8", errors="replace").read()
    if decl.split("\n")[0] in s:
        return
    lines = s.split("\n")
    last = max(i for i, l in enumerate(lines[:250]) if l.startswith("#include"))
    lines.insert(last + 1, decl)
    open(p, "w").write("\n".join(lines))
    print("  %-38s +decl" % rel)


print("patch-kernel-arm64.py: %s" % SRC)

# ---------------------------------------------------------------- process.h: this_core
# aarch64 gcc keeps this_core in x18 (-ffixed-x18); TinyCC ignores the asm("x18")
# register binding.  Read the per-core pointer from TPIDR_EL1 (arch_set_core_base
# writes it there).
patch("base/usr/include/kernel/process.h", """#ifdef __x86_64__
static struct ProcessorLocal __seg_gs * const this_core = 0;
#else
register struct ProcessorLocal * this_core asm("x18");
#endif""",
"""#ifdef __x86_64__
static struct ProcessorLocal __seg_gs * const this_core = 0;
#elif defined(__aarch64__)
/* toaruos-tcc (aarch64 TinyCC): x18 is not reserved - TPIDR_EL1 has the pointer */
extern unsigned long __arch_get_tpidr_el1 (void);
#define this_core ((struct ProcessorLocal *)(uintptr_t)__arch_get_tpidr_el1 ())
#else
register struct ProcessorLocal * this_core asm("x18");
#endif""")

# ---------------------------------------------------------------- version.c
patch("kernel/sys/version.c", """#if (defined(__GNUC__) || defined(__GNUG__)) && !(defined(__clang__) || defined(__INTEL_COMPILER))
# define COMPILER_VERSION "gcc " __VERSION__
#elif (defined(__clang__))
# define COMPILER_VERSION "clang " __clang_version__
#else
# define COMPILER_VERSION "unknown-compiler how-did-you-do-that"
#endif""",
"""/* toaruos-tcc: TinyCC has no __VERSION__ */
#ifndef COMPILER_VERSION
# define COMPILER_VERSION "tcc-aarch64"
#endif""")

# ---------------------------------------------------------------- limits.h
open(os.path.join(SRC, "base/usr/include/limits.h"), "w").write("""#pragma once
/* toaruos-tcc: the limits.h of ToaruOS is a dummy (gcc predefines the values,
   tcc does not) - the values of Linux x86-64 / aarch64 */
#define CHAR_BIT 8
#define SCHAR_MIN (-128)
#define SCHAR_MAX 127
#define UCHAR_MAX 255
#define SHRT_MIN (-32768)
#define SHRT_MAX 32767
#define USHRT_MAX 65535
#define INT_MIN (-2147483647-1)
#define INT_MAX 2147483647
#define UINT_MAX 4294967295U
#define LONG_MAX 9223372036854775807L
#define LONG_MIN (-LONG_MAX-1)
#define ULONG_MAX 18446744073709551615UL
#define LLONG_MAX 9223372036854775807LL
#define LLONG_MIN (-LLONG_MAX-1)
#define ULLONG_MAX 18446744073709551615ULL
#define PATH_MAX 4096
#define NAME_MAX 255
""")
print("  %-38s written" % "base/usr/include/limits.h")

# ---------------------------------------------------------------- arch/aarch64/main.c
F = "kernel/arch/aarch64/main.c"
add_decl(F)
patch(F, 'asm volatile ("mrs %0,CNTPCT_EL0" : "=r"(val));', 'val = __arch_read_cntpct();')
patch(F, 'asm volatile ("mrs %0,CNTFRQ_EL0" : "=r"(val));', 'val = __arch_read_cntfrq();')
patch(F, r'''static void set_tick\(void\) \{\s*asm volatile \(.*?\n\}''',
'''static void set_tick(void) {
\t__arch_timer_set_tick();
}''', regex=True)
patch(F, 'asm volatile ("msr DAIFSet, #0b1111");', '__arch_irq_disable();')
patch(F, r'''\tasm volatile \("msr TPIDR_EL1,%0" : : "r"\(base\)\);\s*
\t/\* this_cpu pointer, which we can tell gcc is reserved
\t \* by our ABI and then bind as a 'register' variable\. \*/\s*
\tasm volatile \("mrs x18, TPIDR_EL1"\);''',
'''\t__arch_set_tpidr_el1(base);''', regex=True)
patch(F, 'asm volatile ("msr TPIDR_EL0,%0" : : "r"(tlsbase));', '__arch_set_tpidr_el0(tlsbase);')
patch(F, 'asm volatile("msr VBAR_EL1, %0" :: "r"(&_exception_vector));',
         '__arch_write_vbar((uintptr_t)&_exception_vector);')
patch(F, '''\tasm volatile ("mrs %0, ESR_EL1" : "=r"(esr));
\tasm volatile ("mrs %0, FAR_EL1" : "=r"(far));
\tasm volatile ("mrs %0, ELR_EL1" : "=r"(elr));
\tasm volatile ("mrs %0, SPSR_EL1" : "=r"(spsr));''',
'''\tesr = __arch_read_esr();
\tfar = __arch_read_far();
\telr = __arch_read_elr();
\tspsr = __arch_read_spsr();''', count=2)
patch(F, '''\t\tasm volatile("mrs %0, MDSCR_EL1" : "=r"(val));
\t\tval &= ~(1 << 0);
\t\tasm volatile("msr MDSCR_EL1, %0" :: "r"(val));''',
'''\t\tval = __arch_read_mdscr();
\t\tval &= ~(1 << 0);
\t\t__arch_write_mdscr(val);''')
patch(F, 'asm volatile ("mrs %0, TPIDR_EL0" : "=r"(tpidr_el0));',
         'tpidr_el0 = __arch_get_tpidr_el0();', count=2)
patch(F, 'asm volatile ("mrs %0, CPACR_EL1" : "=r"(cpacr_el1));',
         'cpacr_el1 = __arch_read_cpacr();')
patch(F, 'asm volatile ("msr CPACR_EL1, %0" :: "r"(cpacr_el1));',
         '__arch_write_cpacr(cpacr_el1);')
patch(F, 'asm volatile ("mrs %0,CNTKCTL_EL1" : "=r"(clken));',
         'clken = __arch_read_cntkctl();')
patch(F, 'asm volatile ("msr CNTKCTL_EL1,%0" :: "r"(clken));',
         '__arch_write_cntkctl(clken);')
patch(F, 'asm volatile ("dc cvau, %0" :: "r"(x));', '__arch_dc_cvau(x);')
patch(F, 'asm volatile ("ic ivau, %0" :: "r"(x));', '__arch_ic_ivau(x);')
patch(F, 'asm volatile ("mrs %0, MIDR_EL1" : "=r"(this_core->midr));',
         'this_core->midr = __arch_read_midr();')

# ---------------------------------------------------------------- arch/aarch64/arch.c
F = "kernel/arch/aarch64/arch.c"
add_decl(F)
patch(F, r'''void arch_enter_user\(uintptr_t entrypoint, int argc, char \* argv\[\], char \* envp\[\], uintptr_t stack\) \{.*?\n\}''',
'''void arch_enter_user(uintptr_t entrypoint, int argc, char * argv[], char * envp[], uintptr_t stack) {
\tupdate_process_times_on_exit();

\t__arch_eret_user((uintptr_t)entrypoint, (uintptr_t)stack, 0,
\t\t(uintptr_t)(long)argc, (uintptr_t)argv, (uintptr_t)envp,
\t\t0, (uintptr_t)this_core->sp_el1);

\t__builtin_unreachable();
}''', regex=True)
patch(F, 'asm volatile ("msr SPSR_EL1, %0" :: "r"(this_core->current_process->thread.context.saved[11]));',
         '__arch_write_spsr((uintptr_t)this_core->current_process->thread.context.saved[11]);')
patch(F, 'asm volatile ("msr ELR_EL1, %0" :: "r"(this_core->current_process->thread.context.saved[10]));',
         '__arch_write_elr((uintptr_t)this_core->current_process->thread.context.saved[10]);')
patch(F, 'asm volatile ("msr SP_EL0, %0" :: "r"(r->user_sp));',
         '__arch_write_sp_el0((uintptr_t)r->user_sp);')
patch(F, 'asm volatile ("mrs %0, ELR_EL1" : "=r"(this_core->current_process->thread.context.saved[10]));',
         'this_core->current_process->thread.context.saved[10] = __arch_read_elr();')
patch(F, 'asm volatile ("mrs %0, SPSR_EL1" : "=r"(this_core->current_process->thread.context.saved[11]));',
         'this_core->current_process->thread.context.saved[11] = __arch_read_spsr();')
patch(F, r'''\tasm volatile\(\s*
\t\t"msr ELR_EL1, %0\\n" /\* entrypoint \*/\s*
\t\t"msr SP_EL0, %1\\n" /\* stack \*/\s*
\t\t"msr SPSR_EL1, %2\\n" /\* spsr from context \*/\s*
\t\t::\s*
\t\t"r"\(config->handler\),\s*
\t\t"r"\(sp\),\s*
\t\t"r"\(0\)\);\s*

\tregister uint64_t x0 __asm__\("x0"\) = cause->si_signo;\s*
\tregister uint64_t x1 __asm__\("x1"\) = sainfo_addr;\s*
\tregister uint64_t x2 __asm__\("x2"\) = ucontext_addr;\s*
\tregister uint64_t x30 __asm__\("x30"\) = 0x516;\s*
\tregister uint64_t x4 __asm__\("x4"\) = \(uintptr_t\)this_core->sp_el1;\s*

\tasm volatile\(\s*
\t\t"mov sp, x4\\n"\s*
\t\t"eret\\nnop\\nnop" :: "r"\(x0\), "r"\(x1\), "r"\(x2\), "r"\(x30\), "r"\(x4\)\);

\t__builtin_unreachable\(\);''',
'''\t__arch_eret_user((uintptr_t)config->handler, (uintptr_t)sp, 0,
\t\t(uintptr_t)cause->si_signo, (uintptr_t)sainfo_addr, (uintptr_t)ucontext_addr,
\t\t0x516, (uintptr_t)this_core->sp_el1);

\t__builtin_unreachable();''', regex=True)
patch(F, r'''void arch_restore_floating\(process_t \* proc\) \{.*?\n\}\s*
/\*\*\s*\n \* @brief Restore FPU registers for this thread\.\s*\n \*/\s*
void arch_save_floating\(process_t \* proc\) \{.*?\n\}''',
'''void arch_restore_floating(process_t * proc) {
\t__arch_fpu_restore(proc->thread.fp_regs,
\t\tproc->thread.context.saved[12],
\t\tproc->thread.context.saved[13]);
}

/**
 * @brief Restore FPU registers for this thread.
 */
void arch_save_floating(process_t * proc) {
\tunsigned long fpcr, fpsr;
\t__arch_fpu_save(proc->thread.fp_regs, &fpcr, &fpsr);
\tproc->thread.context.saved[12] = fpcr;
\tproc->thread.context.saved[13] = fpsr;
}''', regex=True)
patch(F, r'''\t\tuint64_t payload\[2\] = \{0x20026, 0x0\};
\t\tregister uint32_t w0 asm\("w0"\) = 0x18;
\t\tregister uint64_t x1 asm\("x1"\) = \(uintptr_t\)payload;
\t\tasm volatile \("hlt #0xF000" :: "r"\(w0\), "r"\(x1\) : "memory"\);''',
'''\t\tuint64_t payload[2] = {0x20026, 0x0};
\t\t__arch_semihost_exit((uintptr_t)payload);''', regex=True)
patch(F, r'''\t\tregister uint64_t x0 asm\("x0"\) = 0x84000009;
\t\tregister uint64_t x1 asm\("x1"\) = 0;
\t\tasm volatile \("hvc 0" :: "r"\(x0\), "r"\(x1\) : "memory"\);''',
'''\t\t__arch_psci_reset();''', regex=True)
patch(F, r'''void arch_enter_tasklet\(void\) \{.*?\n\}''',
'''/* toaruos-tcc: arch_enter_tasklet is in kernel-rt-aarch64.S */''', regex=True)
patch(F, r'''\tasm volatile \(\s*
\t\t"sevl\\n".*?\n\t\t::"r"\(this_core->cpu_id\+1\),"r"\(target->latch\) : "x2","cc","memory"\);''',
'''\t__arch_spin_lock_acquire(target->latch, this_core->cpu_id + 1);''', regex=True)
patch(F, '__atomic_store_n(target->latch, 0, __ATOMIC_RELEASE);',
         '__arch_atomic_store_release(target->latch, 0);')

# ---------------------------------------------------------------- arch/aarch64/mmu.c
F = "kernel/arch/aarch64/mmu.c"
add_decl(F)
patch(F, '''\tasm volatile ("msr TTBR0_EL1,%0" : : "r"(k2p(&init_page_region)));
\tasm volatile ("msr TTBR1_EL1,%0" : : "r"(k2p(&init_page_region)));
\tasm volatile ("dsb ishst\\ntlbi vmalle1is\\ndsb ish\\nisb" ::: "memory");''',
'''\t__arch_write_ttbr0(k2p(&init_page_region));
\t__arch_write_ttbr1(k2p(&init_page_region));
\t__arch_barrier_tlbi();''')
patch(F, 'asm volatile ("dsb ishst\\ntlbi vmalle1is\\ndsb ish\\nisb" ::: "memory");',
         '__arch_barrier_tlbi();', count=3)
patch(F, 'asm volatile ("dmb sy\\nisb" ::: "memory");', '__arch_dmb_sy_isb();')
patch(F, 'asm volatile ("dc cvau, %0" :: "r"(x));', '__arch_dc_cvau(x);')
patch(F, 'asm volatile ("ic ivau, %0" :: "r"(x));', '__arch_ic_ivau(x);')
patch(F, r'''\tasm volatile \(\s*
\t\t"msr TTBR0_EL1,%0\\n"\s*
\t\t"msr TTBR1_EL1,%0\\n"\s*
\t\t"isb sy\\n"\s*
\t\t"dsb ishst\\n"\s*
\t\t"tlbi vmalle1is\\n"\s*
\t\t"dsb ish\\n"\s*
\t\t"isb\\n" :: "r"\(pml_phys\) : "memory"\);''',
'''\t__arch_write_ttbr0(pml_phys);
\t__arch_write_ttbr1(pml_phys);
\t__arch_barrier_tlbi();''', regex=True)
patch(F, '''\tasm volatile ("msr MAIR_EL1,%0" :: "r"(mair));
\tasm volatile ("mrs %0,MAIR_EL1" : "=r"(mair));''',
'''\t__arch_write_mair(mair);
\tmair = __arch_read_mair();''')

# ---------------------------------------------------------------- arch/aarch64/smp.c
F = "kernel/arch/aarch64/smp.c"
add_decl(F)
patch(F, r'''void smp_bootstrap\(void\) \{.*?\n\}''',
'''extern void smp_bootstrap(void);   /* toaruos-tcc: kernel-rt-aarch64.S */''', regex=True)
patch(F, 'asm volatile ("dc civac, %0\\ndsb sy" :: "r"(&aarch64_stack) : "memory");',
         '__arch_dc_civac_dsb_sy((uintptr_t)&aarch64_stack);')
patch(F, r'''\t\tasm volatile \(\s*
\t\t\t"mov x0, %0\\n"\s*
\t\t\t"mov x1, %1\\n"\s*
\t\t\t"mov x2, %2\\n"\s*
\t\t\t"mov x3, %3\\n"\s*
\t\t\t"hvc 0" :: "r"\(x0\), "r"\(x1\), "r"\(x2\), "r"\(x3\) : "x0","x1","x2","x3"\);''',
'''\t\t__arch_psci_cpu_on(x0, x1, x2, x3);''', regex=True)
patch(F, 'asm volatile ("mrs %0, MAIR_EL1"  : "=r"(aarch64_mair));',
         'aarch64_mair = __arch_read_mair();', count=2)
patch(F, 'asm volatile ("mrs %0, TCR_EL1"   : "=r"(aarch64_tcr));',
         'aarch64_tcr = __arch_read_tcr();', count=2)
patch(F, 'asm volatile ("mrs %0, SCTLR_EL1" : "=r"(aarch64_sctlr));',
         'aarch64_sctlr = __arch_read_sctlr();', count=2)
patch(F, 'asm volatile ("mrs %0, VBAR_EL1"  : "=r"(aarch64_vbar));',
         'aarch64_vbar = __arch_read_vbar();', count=2)
patch(F, r'''\tasm volatile \(\s*
\t\t"dsb ishst\\n"\s*
\t\t"tlbi vmalle1is\\n"\s*
\t\t"dsb ish\\n"\s*
\t\t"isb\\n"\s*
\t\);''', '__arch_barrier_tlbi();', count=2, regex=True)
patch(F, 'asm volatile ("dsb ishst\\ntlbi vmalle1is\\ndsb ish\\nisb" ::: "memory");',
         '__arch_barrier_tlbi();')
patch(F, r'''void rpi_smp_exit_el2\(void\) \{.*?\n\}''',
'''extern void rpi_smp_exit_el2(void);   /* toaruos-tcc: kernel-rt-aarch64.S */''', regex=True)
patch(F, r'''asm volatile \("dc cvac, %0\\n" :: "r"\((&[^)]+)\)\);''',
         r'__arch_dc_cvac((uintptr_t)\1);', count=10, regex=True)
patch(F, 'asm volatile ("dmb sy\\nisb\\ndc cvac, %0\\nisb\\nsev" :: "r"(low_mem) : "memory");',
         '__arch_rpi_wake(low_mem);')

# ---------------------------------------------------------------- arch/aarch64/virtio.c
F = "kernel/arch/aarch64/virtio.c"
add_decl(F)
patch(F, 'asm volatile ("dc ivac, %0\\ndsb sy" :: "r"(&queue->used) : "memory");',
         '__arch_dc_ivac_dsb_sy((uintptr_t)&queue->used);', count=2)
patch(F, 'asm volatile ("dc ivac, %0\\ndsb sy" :: "r"(&buffers[index%queue_size]) : "memory");',
         '__arch_dc_ivac_dsb_sy((uintptr_t)&buffers[index%queue_size]);', count=2)
patch(F, 'asm volatile ("isb\\ndsb sy" :: "r"(buffers) : "memory");',
         '__arch_isb_dsb_sy();', count=2)

# ---------------------------------------------------------------- arch/aarch64/rpi.c, misc/fbterm.c
patch("kernel/arch/aarch64/rpi.c", 'asm volatile ("dc cvac, %0\\n" :: "r"((uintptr_t)&end + i) : "memory");',
      '__arch_dc_cvac((uintptr_t)&end + i);')
add_decl("kernel/arch/aarch64/rpi.c")
patch("kernel/misc/fbterm.c",
      'asm volatile ("dc cvac, %0\\n" :: "r"((uintptr_t)&((uint32_t*)lfb_vid_memory)[y * (lfb_resolution_s/4) + x]) : "memory");',
      '__arch_dc_cvac((uintptr_t)&((uint32_t*)lfb_vid_memory)[y * (lfb_resolution_s/4) + x]);')
add_decl("kernel/misc/fbterm.c")

# ---------------------------------------------------------------- arch/aarch64/bootstub/main.c
F = "kernel/arch/aarch64/bootstub/main.c"
add_decl(F, DECL_BOOT)
patch(F, 'asm volatile ("msr MAIR_EL1,%0" :: "r"(mair));', '__arch_write_mair(mair);')
patch(F, 'asm volatile ("msr TCR_EL1,%0" : : "r"(tcr));', '__arch_write_tcr(tcr);')
patch(F, 'asm volatile ("msr TTBR0_EL1,%0" : : "r"(&_baseTables.l0_base));',
         '__arch_write_ttbr0((uintptr_t)&_baseTables.l0_base);')
patch(F, 'asm volatile ("msr TTBR1_EL1,%0" : : "r"(&_baseTables.l0_base));',
         '__arch_write_ttbr1((uintptr_t)&_baseTables.l0_base);')
patch(F, 'asm volatile ("dsb ishst\\ntlbi vmalle1is\\ndsb ish\\nisb" ::: "memory");',
         '__arch_barrier_tlbi();')
patch(F, 'asm volatile ("msr SCTLR_EL1,%0" : : "r"(sctlr));', '__arch_write_sctlr(sctlr);')

# ---------------------------------------------------------------- context.S: x18 -> TPIDR_EL1
patch("kernel/arch/aarch64/context.S", """arch_restore_context:
    ldr x1, [x18, 16] /* get previous */
    ldr x2, [x18, 0]  /* get current */""",
"""arch_restore_context:
    mrs x9, TPIDR_EL1 /* toaruos-tcc: this_core is no longer in x18 */
    ldr x1, [x9, 16] /* get previous */
    ldr x2, [x9, 0]  /* get current */""")

# ---------------------------------------------------------------- entry.S, bootstrap.S: FP/SIMD on
# TinyCC emits the AAPCS64 variadic prologue (stp q0..q7) even in the kernel; the FP/SIMD
# unit must be enabled before the first dprintf/printf (gcc built the kernel with
# -mgeneral-regs-only and turned the FPU on later only for userspace).
for F in ["kernel/arch/aarch64/entry.S", "kernel/arch/aarch64/bootstub/bootstrap.S"]:
    patch(F, """start:
    ldr x30, =__bootstrap_stack_top""",
"""start:
    mrs x9, cpacr_el1
    orr x9, x9, #(3 << 20)
    msr cpacr_el1, x9
    isb
    ldr x30, =__bootstrap_stack_top""")

print("patch-kernel-arm64.py: done")
