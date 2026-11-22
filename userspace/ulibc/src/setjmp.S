.global setjmp
.global longjmp
.intel_syntax noprefix

setjmp:
    mov [rdi+0], rbx
    mov [rdi+8], rbp
    mov [rdi+16], r12
    mov [rdi+24], r13
    mov [rdi+32], r14
    mov [rdi+40], r15
    lea rcx, [rsp+8]
    mov [rdi+48], rcx
    mov rcx, [rsp]
    mov [rdi+56], rcx
    xor rax, rax
    ret

longjmp:
    mov rbx, [rdi+0]
    mov rbp, [rdi+8]
    mov r12, [rdi+16]
    mov r13, [rdi+24]
    mov r14, [rdi+32]
    mov r15, [rdi+40]
    mov rsp, [rdi+48]
    mov rcx, [rdi+56]
    mov rax, rsi
    test rax, rax
    jnz 1f
    inc rax
1:
    jmp rcx
