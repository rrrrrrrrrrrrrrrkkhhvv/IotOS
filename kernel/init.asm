bits 32
extern kmain
global _start
global _pml4
global panic_loop

section .boot.multiboot
align 8
header_start:
    dd 0xE85250D6
    dd 0x0
    dd header_end - header_start
    dd 0x100000000 - (0xE85250D6 + 0 + (header_end - header_start))
align 8
info_start:
    dw 0x0001
    dw 0x0000
    dd (info_end - info_start)
    dd 4
    dd 8
info_end:
align 8
    dw 0
    dw 0
    dd 8
header_end:

section .boot.bss nobits alloc write align=4096
    alignb 4096
_pml4:
    resb 4096
    alignb 4096
_pdp:
    resb 4096
    alignb 4096
_pdp_high:
    resb 4096
    alignb 4096
_pd:
    resb 4096
    alignb 4096
_boot_stack_bottom:
    resb 4096
_boot_stack_top:

section .boot.data progbits alloc write
gdt:
    dq 0 ; null
    dq 0x00209A0000000000 ; entry 1 64-bit code,    selector 0x08
    dq 0x0000920000000000 ; entry 2 data selector 0x10
gdt_end:

gdt_ptr:
    dw gdt_end - gdt - 1
    dd gdt

section .boot.text progbits alloc exec
_start:
    mov esi, eax
    mov edi, ebx
    mov esp, _boot_stack_top

    pushfd  ; check for cpuid
    pop eax
    mov ebx, eax
    xor eax, 0x00200000
    push eax
    popfd
    pushfd
    pop eax
    push ebx
    popfd
    xor eax, ebx
    test eax, 0x00200000
    jz _cpu_unsupported

    mov eax, 0x80000000 ; check for extended leaves
    cpuid
    cmp eax, 0x80000001
    jb _cpu_unsupported
    
    mov eax, 0x80000001 ; check for 64 bit (long) mode and No Execute
    cpuid
    test edx, 0x20100000
    jz _cpu_unsupported

    ; setup pml4
    mov eax, _pdp
    or eax, 0b11
    mov [_pml4], eax
    mov [_pml4 + 256 * 8], eax

    mov eax, _pdp_high
    or eax, 0b11
    mov [_pml4 + 511 * 8], eax

    ; setup pdp
    mov eax, _pd
    or eax, 0b11
    mov [_pdp], eax

    ; setup high pdp
    mov eax, _pd
    or eax, 0b11
    mov [_pdp_high + 510 * 8], eax

    mov ebx, 0
_pd_loop:
    mov eax, 0x200000
    mul ebx
    or eax, 0b10000011
    mov [_pd + ebx * 8], eax
    inc ebx
    cmp ebx, 512
    jnz _pd_loop ; i know what this does now :) and i wrote it! and i LEARNED!!!    why am i so silly       IDK!
    ; enable Physical Address Extension
    mov eax, cr4
    or eax, 1 << 5 ; bit 5
    mov cr4, eax
    ; point CR3 to PML4
    mov eax, _pml4
    mov cr3, eax
    ; enable 64 bit (long) mode
    mov ecx, 0xC0000080
    rdmsr
    or eax, 0b100100000000
    wrmsr
    ; enable paging
    mov eax, cr0
    or eax, 0b10000000000000010000000000000000
    mov cr0, eax
    
    lgdt [gdt_ptr] ; load gdt

    jmp 0x08:_start_64

_cpu_unsupported:
    mov eax, 0xB8000
    mov ebx, _unsupported_str
_cpu_unsupported_loop:
    mov ecx, [ebx]
    mov [eax], ecx
    mov [eax], 0x0F
    cmp ebx, _end_unsupported_str - _unsupported_str
    add eax, 2
    inc ebx
    jnz _cpu_unsupported_loop
_halt:
    cli
_halt_loop:
    hlt
    jmp _halt_loop

section .boot.rodata progbits alloc noexec
_unsupported_str:
    db 0x49, 0x6F, 0x74, 0x4F, 0x53, 0x20, 0x64, 0x6F, 0x65, 0x73, 0x20, 0x6E, 0x6F, 0x74, 0x20, 0x73, 0x75, 0x70, 0x70, 0x6F, 0x72, 0x74, 0x20, 0x78, 0x38, 0x36
_end_unsupported_str:

bits 64
section .bss
_stack_bottom:
    resb 0x4000
_stack_top:

section .boot.text progbits alloc exec
_start_64:
    mov ax, 0x10
    mov ds, ax
    mov ss, ax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    mov rax, _high_start
    jmp rax

section .text
_high_start:
    mov rsp, _stack_top ; new stack
    call kmain

panic_loop:
    cli
    hlt
    jmp panic_loop