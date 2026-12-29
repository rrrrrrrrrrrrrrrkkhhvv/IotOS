#include <stdbool.h>
#include <stdint.h>
#include "../../thread-man.h"
#include "../../kernel-init.h"
#include "ata_disk.h"

static bool ata_in_use = false;
volatile bool ata_fired = false;

uint32_t lba28_sectors;

void insw(uint16_t port, void *addr, uint64_t count) {
    __asm__ volatile (
        "cld; rep insw"
        : "+D"(addr), "+c"(count)
        : "d"(port)
        : "memory"
    );
}

void outsw(uint16_t port, const void *addr, uint64_t count) {
    __asm__ volatile (
        "cld; rep outsw"
        : "+S"(addr), "+c"(count)
        : "d"(port)
        : "memory"
    );
}


void ata_get() {
    while (__atomic_test_and_set(&ata_in_use, __ATOMIC_ACQUIRE)) {
        switch_next_thread();
    }
}

void ata_free() {
    __atomic_clear(&ata_in_use, __ATOMIC_RELEASE);
}

void ata_wait() {
    for (int i = 0; i < 15; i++) inb(0x3F6);
}

bool ata_init() {
    outb(0x3F6, 0x02);
    outb(ATA_PRI_BASE + 6, 0xA0);
    ata_wait();
    outb(ATA_PRI_BASE + 2, 0);
    outb(ATA_PRI_BASE + 3, 0);
    outb(ATA_PRI_BASE + 4, 0);
    outb(ATA_PRI_BASE + 5, 0);
    outb(ATA_PRI_BASE + 7, 0xEC);
    
    uint8_t status = inb(ATA_PRI_BASE + 7);
    send_uart_string("\n[KERNEL/ATA:INFO] ata master status: ");
    send_uart_hex_32(status);
    if (status == 0 || status == 0xFF) return false;
    while ((status >> 7) & 1) status = inb(ATA_PRI_BASE + 7);

    for (;;) {
        if (status & (1 << 0)) return false;
        if (status & (1 << 3)) break;
        status = inb(ATA_PRI_BASE + 7);
    }


    if (inb(ATA_PRI_BASE + 4) != 0 || inb(ATA_PRI_BASE + 5) != 0) return false;
    
    uint16_t words[256];
    insw(ATA_PRI_BASE, &words, 256);
    lba28_sectors = words[60] | ((uint32_t)words[61] << 16);
    send_uart_string("\n[KERNEL/ATA:INFO] LBA28 sectors: "); send_uart_hex_32(lba28_sectors);

    inb(ATA_PRI_BASE + 7);
    outb(0x3F6, 0);

    return true;
}

bool ata_read_blocks(uint64_t block, uint16_t amount, uint16_t *buffer) {
    if (amount == 0) return true;
    if (amount > 256) return false;
    
    ata_get();
    
    uint8_t status = inb(ATA_PRI_BASE + 7);
    while ((status >> 7) & 1) status = inb(ATA_PRI_BASE + 7);
    
    outb(ATA_PRI_BASE + 6, (0xE0 | ((block >> 24) & 0x0F)));
    ata_wait();
    outb(ATA_PRI_BASE + 2, amount == 256 ? 0 : amount);
    outb(ATA_PRI_BASE + 3, block & 0xFF);
    outb(ATA_PRI_BASE + 4, (block >> 8) & 0xFF);
    outb(ATA_PRI_BASE + 5, (block >> 16) & 0xFF);

    status = inb(ATA_PRI_BASE + 7);
    ata_fired = false;
    outb(ATA_PRI_BASE + 7, 0x20);

    for (int i = 0; i < amount; i++) {
        while (!ata_fired) switch_next_thread();
        status = inb(ATA_PRI_BASE + 7);
        if ((status >> 5) & 1 || status & 1) { ata_free(); return false; }
        ata_fired = false;
        insw(ATA_PRI_BASE, buffer + (i * 256), 256);
    }

    ata_free();
    return true;
}

bool ata_write_blocks(uint64_t block, uint16_t amount, const uint16_t *buffer) {
    if (amount == 0) return true;
    if (amount > 256) return false;
    if (!buffer) return false;
    
    ata_get();
    
    uint8_t status = inb(ATA_PRI_BASE + 7);
    while ((status >> 7) & 1) status = inb(ATA_PRI_BASE + 7);
    
    outb(ATA_PRI_BASE + 6, (0xE0 | ((block >> 24) & 0x0F)));
    ata_wait();
    outb(ATA_PRI_BASE + 2, amount == 256 ? 0 : amount);
    outb(ATA_PRI_BASE + 3, block & 0xFF);
    outb(ATA_PRI_BASE + 4, (block >> 8) & 0xFF);
    outb(ATA_PRI_BASE + 5, (block >> 16) & 0xFF);

    status = inb(ATA_PRI_BASE + 7);
    ata_fired = false;
    outb(ATA_PRI_BASE + 7, 0x30);

    ata_wait(); 
    for (;;) {
        status = inb(ATA_PRI_BASE + 7);
        if (!((status >> 7) & 1)) {
            if ((status >> 5) & 1 || status & 1) { ata_free(); return false; }
            if ((status >> 3) & 1) break;
        }
    }
    
    for (int i = 0; i < amount; i++) {
        outsw(ATA_PRI_BASE, buffer + (i * 256), 256);
        while (!ata_fired) switch_next_thread();
        status = inb(ATA_PRI_BASE + 7);
        if ((status >> 5) & 1 || status & 1) { ata_free(); return false; }
        ata_fired = false;
    }

    ata_fired = false;
    outb(ATA_PRI_BASE + 7, 0xE7);
    while (!ata_fired) switch_next_thread();

    status = inb(ATA_PRI_BASE + 7);
    if (((status >> 5) & 1) || (status & 1)) { ata_free(); return false; }

    ata_free();
    return true;
}