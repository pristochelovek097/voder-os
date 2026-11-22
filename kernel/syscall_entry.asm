; Voder OS - System Call Entry Point
; Uses interrupt 0x80 for system calls

section .text
bits 64

extern syscall_dispatch

global syscall_handler

; System call handler
; Arguments passed in registers (System V ABI):
;   rax = syscall number
;   rdi = arg1
;   rsi = arg2
;   rdx = arg3
;   r10 = arg4 (rcx is used by syscall instruction, so we use r10)
; Return value in rax

syscall_handler:
    ; Save all registers
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    ; Save segment registers
    mov rax, ds
    push rax
    mov rax, es
    push rax
    mov rax, fs
    push rax
    mov rax, gs
    push rax

    ; Set up kernel data segments
    mov ax, 0x10    ; Kernel data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Get syscall number and arguments from saved registers
    ; Stack layout after pushes (from top):
    ; [rsp+0]  = gs, [rsp+8]  = fs, [rsp+16] = es, [rsp+24] = ds
    ; [rsp+32] = r15, [rsp+40] = r14, [rsp+48] = r13, [rsp+56] = r12
    ; [rsp+64] = r11, [rsp+72] = r10, [rsp+80] = r9,  [rsp+88] = r8
    ; [rsp+96] = rbp, [rsp+104]= rdi, [rsp+112]= rsi, [rsp+120]= rdx
    ; [rsp+128]= rcx, [rsp+136]= rbx, [rsp+144]= rax
    
    mov rdi, [rsp + 144]  ; syscall_num (saved rax)
    mov rsi, [rsp + 104]  ; arg1 (saved rdi)
    mov rdx, [rsp + 112]  ; arg2 (saved rsi)
    mov rcx, [rsp + 120]  ; arg3 (saved rdx)
    mov r8,  [rsp + 72]   ; arg4 (saved r10)

    ; Call C dispatcher
    call syscall_dispatch

    ; Return value is in rax, save it
    mov [rsp + 144], rax  ; Store return value in saved rax

    ; Restore segment registers
    pop rax
    mov gs, ax
    pop rax
    mov fs, ax
    pop rax
    mov es, ax
    pop rax
    mov ds, ax

    ; Restore all registers
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax     ; This contains the return value

    ; Send EOI to PIC
    push rax
    mov al, 0x20
    out 0x20, al
    pop rax

    ; Return from interrupt
    iretq
