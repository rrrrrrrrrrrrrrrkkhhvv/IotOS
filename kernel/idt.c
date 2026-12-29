#include <stdbool.h>
#include <stdint.h>
#include "kernel-init.h"
#include "driver/hid/ps2_kb.h"
#include "driver/blockdevice/ata_disk.h"
#include "thread-man.h"

void irq_unmask(uint8_t irq) {
    uint16_t port = irq < 8 ? 0x21 : 0xA1;
    if (irq >= 8) { irq -= 8; }
    outb(port, inb(port) & ~(1 << irq));
}

void irq_mask(uint8_t irq) {
    uint16_t port = irq < 8 ? 0x21 : 0xA1;
    if (irq >= 8) { irq -= 8; }
    outb(port, inb(port) | (1 << irq));
}

struct idt_entry {
    uint16_t offset_low_low;
    uint16_t selector;
    uint16_t  flags;
    uint16_t offset_low_high;
    uint32_t offset_high;
    uint32_t reserved;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint64_t base;
} __attribute__((packed));

struct registers {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t int_no, err_code;
    uint64_t rip, cs, rflags, rsp, ss;
};

static struct idt_entry idt[256];
static struct idt_ptr   idtp;

volatile uint64_t clock_counter = 0;

extern uint64_t isr_stub_table[48];

void idt_set_entry(uint8_t index, uint64_t offset, uint16_t selector, uint16_t flags) {
    idt[index].reserved = 0;
    idt[index].offset_low_low = offset & 0xFFFF;
    idt[index].offset_low_high = (offset >> 16) & 0xFFFF;
    idt[index].offset_high = (offset >> 32) & 0xFFFFFFFF;
    idt[index].flags = flags;
    idt[index].selector = selector;
}

void init_idt(void) {
    idtp.limit = sizeof(idt) - 1;
    idtp.base  = (uint64_t)&idt;

    for (int i = 0; i < 256; i++) {
        idt_set_entry(i, 0, 0, 0);
    }

    for (int i = 0; i < 48; i++) {
        idt_set_entry(i, isr_stub_table[i], 0x08, i == 8 ? 0b1000111000000001 : 0b1000111000000000);
    }

    __asm__ volatile ("lidt (%0)" : : "r" (&idtp) : "memory");

    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);

    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);
}

void keyboard_irq() {
    on_keyboard_int();
}

void isr_handler(struct registers *regs) {
    if (regs->int_no >= 32 && regs->int_no < 48) {
        uint8_t irq = regs->int_no - 32;
        if (irq == 0) {
            clock_counter++;
            outb(0x20, 0x20);
            switch_next_thread();
            return;
        }
        else if (irq == 1) keyboard_irq();
        else if (irq == 14 || irq == 15) {
            inb(ATA_PRI_BASE + 7);
            ata_fired = true;
            //send_uart('e'); // REMOVE ONLY FOR DEBUG // the e inotr
        }
        if (irq >= 8) outb(0xA0, 0x20);
        outb(0x20, 0x20);
        return;
    }
    send_uart_string("\n");
    
    if (regs->int_no == 14) {
        send_uart_string("[SYSTEM:ERR:FATAL] Page fault:\n  Fault address: ");
        uint64_t volatile cr2 = 0;
        uint64_t volatile cr3 = 0;
        __asm__ volatile ( "mov %%cr2, %0" : "=r" (cr2) : : );
        __asm__ volatile ( "mov %%cr3, %0" : "=r" (cr3) : : );
        send_uart_hex_64(cr2);
        send_uart_string("\n  Instruction pointer: ");
        send_uart_hex_64(regs->rip);
        send_uart_string("\n  Stack pointer: ");
        send_uart_hex_64(regs->rsp);
        send_uart_string("\n  Page table base: ");
        send_uart_hex_64(cr3);
        send_uart_string("\n  Code segment: ");
        send_uart_hex_64(regs->cs);
        send_uart_string("\n  P: ");
        send_uart_string(regs->err_code & 0x01 ? "1" : "0" );
        send_uart_string("\n  W: ");
        send_uart_string(regs->err_code & 0x02 ? "1" : "0" );
        send_uart_string("\n  U: ");
        send_uart_string(regs->err_code & 0x04 ? "1" : "0" );
        send_uart_string("\n  R: ");
        send_uart_string(regs->err_code & 0x08 ? "1" : "0" );
        send_uart_string("\n  I: ");
        send_uart_string(regs->err_code & 0x10 ? "1" : "0" );
    }
    
    if (regs->int_no < 32) {
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }
}