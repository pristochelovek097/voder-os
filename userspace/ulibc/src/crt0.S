/* Minimal C runtime entry point for static-PIE user programs.
 *
 * Programs that provide their own _start (hello, bash) keep it: the linker
 * only pulls this object in when _start is still undefined. Relocations are
 * applied by the kernel before entering ring 3, so by the time we get here
 * the image is fully relocated. */

.section .text
.global _start
.type _start, @function

_start:
    xor %rbp, %rbp
    xor %rdi, %rdi          /* argc */
    xor %rsi, %rsi          /* argv */
    and $-16, %rsp          /* keep the ABI stack alignment */
    call main
    mov %eax, %edi
    call _exit

1:  hlt
    jmp 1b

.size _start, . - _start
