/* ap-bootstrap-x86_64.S - AP startup for the TinyCC-only x86-64 kernel.
 * GNU as version of ap-bootstrap.pasm. smp.c patches the two immediate values
 * through labels, copies the real-mode part to physical page 0x1000 and fills
 * its GDT pointer at offset 0x40.
 */

.section .text
.code64
.globl _ap_premain
.type _ap_premain, @function
_ap_premain:
    mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %ss
    mov $0x33, %ax
    ltr %ax
    mov _ap_stack_base(%rip), %rsp
    callq ap_main
.Lap_idle:
    jmp .Lap_idle

.section .shit,"ax",@progbits
.code16
.globl _ap_bootstrap_start
.globl _ap_pml4_imm
.globl _ap_jmp_imm
.globl _ap_bootstrap_gdtp
.globl _ap_bootstrap_end
_ap_bootstrap_start:
    mov $0xa0, %eax                 /* PAE */
    mov %eax, %cr4
    .byte 0x66, 0xba                /* mov $imm32, %edx */
_ap_pml4_imm:
    .long 0x77777777
    mov %edx, %cr3
    mov $0xc0000080, %ecx           /* EFER */
    rdmsr
    or $0x100, %eax                 /* LME */
    wrmsr
    mov $0x80000011, %ebx
    mov %ebx, %cr0
    addr32 lgdtl %cs:_ap_bootstrap_gdtp-_ap_bootstrap_start
    .byte 0x66, 0xea                /* data32 ljmp $0x08, $imm32 */
_ap_jmp_imm:
    .long 0x5a5a5a5a
    .word 0x0008
    .balign 16, 0
_ap_bootstrap_gdtp:
    .word 0
    .quad 0
_ap_bootstrap_end:

.section .note.GNU-stack,"",@progbits
