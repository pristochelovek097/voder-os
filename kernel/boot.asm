; Voder OS Kernel Entry Point

section .text
bits 64

extern kernel_main

global kernel_start
kernel_start:
    ; Set up stack
    mov rsp, stack_top
    
    ; Clear direction flag
    cld
    
    ; Call kernel main
    call kernel_main
    
    ; Halt if kernel_main returns
.hang:
    cli
    hlt
    jmp .hang

section .bss
align 16
stack_bottom:
    resb 16384  ; 16 KB stack
stack_top:
