[bits 64]
global _start
extern kernel_main
extern __bss_start
extern __bss_end

section .text
_start:
    cld
    push rdi
    mov rdi, __bss_start
    mov rcx, __bss_end
    sub rcx, rdi
    xor eax, eax
    rep stosb
    pop rdi
    call kernel_main
.halt:
    hlt
    jmp .halt
