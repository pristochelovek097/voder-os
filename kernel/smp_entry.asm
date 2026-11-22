; Voder OS - AP bootstrap trampoline
; Limine calls this with RDI = struct limine_smp_info *
; We switch to a private kernel stack before calling C code.

bits 64
section .text

extern ap_main
extern ap_stack_tops

global ap_entry_trampoline
ap_entry_trampoline:
    ; struct limine_smp_info: processor_id(0), lapic_id(4), reserved(8),
    ; goto_address(16), extra_argument(24)
    mov rax, [rdi + 24]
    lea rdx, [rel ap_stack_tops]
    mov rsp, [rdx + rax * 8]
    and rsp, -16
    xor rbp, rbp

    ; RDI still points at the SMP info structure
    call ap_main

.hang:
    cli
    hlt
    jmp .hang

; APIC timer vector (48 / 0x30)
extern apic_timer_handler
global apic_timer_stub
apic_timer_stub:
    push rax
    call apic_timer_handler
    pop rax
    iretq

; IPI work vector (49 / 0x31): save all volatile registers
extern smp_ipi_handler
global smp_ipi_stub
smp_ipi_stub:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    call smp_ipi_handler
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    iretq

; Spurious APIC interrupt vector (255 / 0xFF)
global apic_spurious_stub
apic_spurious_stub:
    iretq
