/* kernel-rt-x86_64.S - GNU as version of kernel-rt.asm for the TinyCC-only build.
 * The patched C sources call these helpers where GCC used inline assembly or
 * __sync builtins. Arguments and return values follow the x86-64 SysV ABI.
 */

.macro FUNC name
.globl \name
.type \name, @function
\name:
.endm

.set MSR_FSBASE,  0xc0000100
.set MSR_GSBASE,  0xc0000101
.set MSR_KGSBASE, 0xc0000102

.section .text
FUNC __arch_cli
    cli
    ret
FUNC __arch_sti
    sti
    ret
FUNC __arch_hlt
    hlt
    ret
FUNC __arch_pause
    pause
    ret
FUNC __arch_clts
    clts
    ret
FUNC __arch_swapgs
    swapgs
    ret

FUNC __arch_get_gs
    mov $MSR_GSBASE, %ecx
    rdmsr
    shl $32, %rdx
    or %rdx, %rax
    ret

FUNC __arch_set_gs
    mov $MSR_GSBASE, %ecx
    mov %rdi, %rax
    mov %rdi, %rdx
    shr $32, %rdx
    wrmsr
    mov $MSR_KGSBASE, %ecx
    wrmsr
    swapgs
    ret

FUNC __arch_set_fs
    mov $MSR_FSBASE, %ecx
    mov %rdi, %rax
    mov %rdi, %rdx
    shr $32, %rdx
    wrmsr
    ret

FUNC __arch_wrmsr
    mov %edi, %ecx
    mov %rsi, %rax
    mov %rsi, %rdx
    shr $32, %rdx
    wrmsr
    ret

FUNC __arch_rdmsr
    mov %edi, %ecx
    rdmsr
    shl $32, %rdx
    or %rdx, %rax
    ret

FUNC __arch_rdtsc
    rdtsc
    shl $32, %rdx
    or %rdx, %rax
    ret

FUNC __arch_cpuid
    push %rbx
    mov %edi, %eax
    xor %ecx, %ecx
    cpuid
    mov %eax, 0(%rsi)
    mov %ebx, 4(%rsi)
    mov %ecx, 8(%rsi)
    mov %edx, 12(%rsi)
    pop %rbx
    ret

FUNC __arch_lgdt
    lgdt (%rdi)
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov $0x33, %ax
    ltr %ax
    ret

FUNC __arch_lidt
    lidt (%rdi)
    ret

FUNC __arch_invlpg
    invlpg (%rdi)
    ret

FUNC __arch_read_cr0
    mov %cr0, %rax
    ret
FUNC __arch_read_cr2
    mov %cr2, %rax
    ret
FUNC __arch_read_cr3
    mov %cr3, %rax
    ret
FUNC __arch_write_cr0
    mov %rdi, %cr0
    ret
FUNC __arch_write_cr3
    mov %rdi, %cr3
    ret

FUNC __arch_fxsave
    fxsave (%rdi)
    ret
FUNC __arch_fxrstor
    fxrstor (%rdi)
    ret

FUNC __arch_bar
    lock addl $0, -4(%rsp)
    ret

FUNC __arch_outb
    mov %esi, %eax
    mov %di, %dx
    out %al, %dx
    ret

/* struct regs: 15 registers, int_no and err_code precede the iretq frame. */
FUNC __arch_iret_to_user
    mov %rdi, %r9
    mov %rsi, %rdi
    mov %rdx, %rsi
    mov %rcx, %rdx
    pushq 168(%r9)
    pushq 160(%r9)
    pushq 152(%r9)
    pushq 144(%r9)
    pushq 136(%r9)
    swapgs
    iretq

.globl arch_resume_user
.type arch_resume_user, @function
FUNC __arch_resume_user
arch_resume_user:
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rbp
    pop %rdi
    pop %rsi
    pop %rdx
    pop %rcx
    pop %rbx
    pop %rax
    add $16, %rsp
    swapgs
    iretq

FUNC __arch_sti_hlt_cli
    sti
    hlt
    cli
    ret

FUNC __arch_halt_forever
    cli
.Lhalt_forever:
    hlt
    jmp .Lhalt_forever

FUNC __arch_pat_setup
    mov $0x277, %ecx
    rdmsr
    or $0x1000000, %edx
    and $0xf9ffffff, %edx
    wrmsr
    ret

FUNC __arch_fpu_init
    clts
    mov %cr0, %rax
    and $0xfffd, %ax
    or $0x10, %ax
    mov %rax, %cr0
    fninit
    mov %cr0, %rax
    and $0xfffb, %ax
    or $2, %ax
    mov %rax, %cr0
    mov %cr4, %rax
    or $0x600, %rax
    mov %rax, %cr4
    push $0x1f80
    ldmxcsr (%rsp)
    add $8, %rsp
    ret

/* Freestanding stubs needed by the compiler runtimes. */
FUNC abort
    cli
.Labort_halt:
    hlt
    jmp .Labort_halt

.section .data
.globl stdout
.type stdout, @object
stdout:
    .quad 0
.section .text

FUNC write
    xor %eax, %eax
    ret
FUNC fflush
    xor %eax, %eax
    ret
FUNC atexit
    xor %eax, %eax
    ret

FUNC __sync_lock_test_and_set
    mov %esi, %eax
    xchg %eax, (%rdi)
    ret
FUNC __sync_lock_release
    movl $0, (%rdi)
    ret
FUNC __sync_or_and_fetch
    lock orq %rsi, (%rdi)
    mov (%rdi), %rax
    ret
FUNC __sync_and_and_fetch
    lock andq %rsi, (%rdi)
    mov (%rdi), %rax
    ret
FUNC __sync_fetch_and_add
    mov (%rdi), %rax
    lock addq %rsi, (%rdi)
    ret

FUNC __arch_debug_tick
    mov $0x3f8, %dx
    mov $33, %al
    out %al, %dx
    ret

.section .note.GNU-stack,"",@progbits
