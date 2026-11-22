; Voder OS - GDT Assembly Functions

section .text
bits 64

; Load GDT
; void gdt_load(uint64_t gdt_ptr_addr);
global gdt_load
gdt_load:
    ; Load new GDT
    lgdt [rdi]
    
    ; Reload data segment registers with new kernel data segment
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    
    ; Reload CS using a far return
    push 0x08                 ; Kernel Code Segment selector (index 1)
    lea rax, [rel .reload_cs]
    push rax
    retfq                     ; Far return pops RIP and then CS
.reload_cs:
    ret
    
; Load TSS
; void tss_load(uint16_t tss_selector);
global tss_load
tss_load:
    ltr di                  ; Load Task Register with TSS selector
    ret
