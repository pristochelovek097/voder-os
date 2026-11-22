; Voder OS - User Mode Entry
; This file contains assembly code for switching from kernel mode (ring 0)
; to user mode (ring 3) using the iretq instruction.

section .text
bits 64

; External symbols
global enter_usermode

; Enter user mode
; Parameters (System V AMD64 ABI):
;   rdi = user code address (RIP)
;   rsi = user stack address (RSP)
;   rdx = user data segment selector
;   rcx = user code segment selector
enter_usermode:
    ; Disable interrupts during transition
    cli
    
    ; Save parameters
    mov r8, rdi     ; user RIP
    mov r9, rsi     ; user RSP
    mov r10, rdx    ; user data segment
    mov r11, rcx    ; user code segment
    
    ; Set up data segments for user mode
    mov ax, r10w    ; user data segment selector
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    ; Build iretq stack frame
    ; Stack layout for iretq (from top to bottom):
    ;   SS (stack segment)
    ;   RSP (stack pointer)
    ;   RFLAGS
    ;   CS (code segment)
    ;   RIP (instruction pointer)
    
    push r10        ; SS (user data segment with RPL=3)
    push r9         ; RSP (user stack pointer)
    
    ; Push RFLAGS with interrupts enabled (IF=1)
    pushfq
    pop rax
    or rax, 0x200   ; Set IF (interrupt flag)
    push rax
    
    push r11        ; CS (user code segment with RPL=3)
    push r8         ; RIP (user entry point)
    
    ; Clear all general purpose registers for security
    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor rsi, rsi
    xor rdi, rdi
    xor rbp, rbp
    xor r8, r8
    xor r9, r9
    xor r10, r10
    xor r11, r11
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15
    
    ; Jump to user mode!
    ; This will pop: RIP, CS, RFLAGS, RSP, SS
    ; and switch to ring 3
    iretq
    
    ; We should never reach here
    ud2
