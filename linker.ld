KERNEL_VMA = 0xFFFFFFFF80000000;

ENTRY(_start)
SECTIONS {
    . = 1M;
    k_phys_start = .;
    .boot.multiboot : { KEEP(*(.boot.multiboot)) }
    .boot.text : { *(.boot.text*) }
    .boot.rodata : { *(.boot.rodata*) }
    .boot.data : { *(.boot.data*) }
    . = ALIGN(4K);
    .boot.bss : { *(.boot.bss*) }
    . = ALIGN(4K);

    . += KERNEL_VMA;
    .text : AT(ADDR(.text) - KERNEL_VMA) {
        text_start = .;
        *(.text*)
        text_end = .;
    }
    . = ALIGN(4K);
    .rodata : AT(ADDR(.rodata) - KERNEL_VMA) {
        rodata_start = .;
        *(.rodata*)
        rodata_end = .;
    }
    . = ALIGN(4K);
    .data : AT(ADDR(.data) - KERNEL_VMA) {
        data_start = .;
        *(.data*)
        data_end = .;
    }
    . = ALIGN(4K);
    .bss : AT(ADDR(.bss) - KERNEL_VMA) {
        bss_start = .;
        *(.bss*) *(COMMON)
        bss_end = .;
    }
    k_end = .;
    k_phys_end = k_end - KERNEL_VMA;

    . = ALIGN(4K);
    . = . + 4096 * 32;
    heap_start = .;

    /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}