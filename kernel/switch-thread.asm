bits 64
global switch_thread
global thread_init
extern thread_end

section .text
switch_thread:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [rdi], rsp ; save stack pointer in first arguments location
    mov rsp, [rsi] ; restore stack pointer from the second arguments location
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret

thread_init:
    sti
    sub rsp, 8
    call r15
    add rsp, 8
    call thread_end

user_thread_init:
    sti
    sub rsp, 8

    push 0x18 | 3
    push r14
    push 0x202
    push 0x20 | 3
    push r15
    iretq

    add rsp, 8
    call thread_end